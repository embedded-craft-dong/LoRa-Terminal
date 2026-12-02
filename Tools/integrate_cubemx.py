# @learning ZH: integrate_cubemx 工程工具，在电脑运行。
# EN: Project tool: integrate_cubemx, executed on the host.
"""CubeMX 重新生成后的幂等接入。仅写指定 USER CODE 块和工程文件组。
执行：python Tools/integrate_cubemx.py；失败时不吞掉异常。
"""
from pathlib import Path
import re, json, hashlib, zipfile, xml.etree.ElementTree as ET
ROOT = Path(__file__).resolve().parents[1]
STATE_FILE = ROOT/'Build/integration_state.json'
PREVIOUS = json.loads(STATE_FILE.read_text(encoding='utf8')) if STATE_FILE.exists() else {}
NEXT_STATE = {}
STAGED = {}
# ZH: 函数 digest；所属工具 integrate_cubemx。
# EN: digest
def digest(text): return hashlib.sha256(text.strip().encode('utf8')).hexdigest()
# ZH: 函数 section；所属工具 integrate_cubemx。
# EN: section
def section(relative, tag, content):
    # ZH: 注释仅写入已由产品管理的USER块。EN: Annotate product-managed USER blocks only.
    content = '  /* ZH: 产品接入点（'+tag+'）；业务实现位于Application/Platform，CubeMX块外保持生成器所有。\n   * EN: Product integration hook; behavior lives in Application/Platform. Keep generated regions outside USER blocks intact. */\n' + content
    path = ROOT / relative
    text = STAGED.get(path, path.read_text(encoding='utf-8-sig'))
    pattern = r'(/\* USER CODE BEGIN '+re.escape(tag)+r' \*/).*?(/\* USER CODE END '+re.escape(tag)+r' \*/)'
    matches = list(re.finditer(pattern, text, re.S))
    if len(matches) != 1: raise RuntimeError(f'{relative}: expected one USER block {tag}')
    key = relative+'::'+tag
    current = text[matches[0].start(1)+len(matches[0][1]):matches[0].start(2)]
    if key in PREVIOUS and digest(current) != PREVIOUS[key]:
        with zipfile.ZipFile(ROOT/'Migration/cubemx_before_refactor.zip') as archive:
            original = archive.read(relative).decode('utf-8-sig').replace('\r\n','\n')
        baseline = re.search(pattern, original, re.S)
        baseline_body = original[baseline.start(1)+len(baseline[1]):baseline.start(2)] if baseline else ''
        if current.strip() and digest(current) != digest(baseline_body):
            raise RuntimeError(f'{key}: user code changed; merge this block manually before integrating')
    NEXT_STATE[key] = digest(content)
    text = re.sub(pattern, lambda match: match[1]+'\n'+content+'\n  '+match[2], text, flags=re.S)
    STAGED[path] = text
section('Core/Inc/FreeRTOSConfig.h','Defines','#undef configUSE_IDLE_HOOK\n#define configUSE_IDLE_HOOK 1')
section('Core/Src/main.c','Includes','#include "app_platform.h"\n#include "app_startup_stm32.h"\n#include "app_usb_power_stm32.h"\n/* 只在本文件替换生成调用，避免USB授权后重复GPIO初始化清掉PD14。 / Initialize generated GPIO once, before USB permission. */\n#define MX_GPIO_Init app_startup_stm32_gpio_once')
section('Core/Src/main.c','1','  app_platform_vector_init();')
section('Core/Src/main.c','Init','  app_platform_early_hold();\n  app_startup_stm32_prepare();')
section('Core/Src/main.c','SysInit','  app_startup_stm32_clock_ready();')
section('Core/Src/main.c','2','  app_startup_stm32_peripherals_ready();')
section('Core/Src/main.c','Callback 1','  if (htim->Instance == TIM6) app_usb_power_poll();')
section('Core/Src/main.c','Error_Handler_Debug','  app_platform_fault(0xF001U);')
section('Core/Src/freertos.c','Includes','#include "app_runtime.h"\n#include "app_platform.h"')
section('Core/Src/freertos.c','StartDefaultTask','  if (!app_runtime_start()) app_platform_fault(0xF002U);\n  osThreadExit();')
section('Core/Src/freertos.c','4','void vApplicationStackOverflowHook(xTaskHandle task, signed char *name)\n{\n  (void)task; (void)name;\n  app_platform_fault(0xF003U);\n}')
section('Core/Src/freertos.c','5','void vApplicationMallocFailedHook(void)\n{\n  app_platform_fault(0xF004U);\n}')
section('Core/Src/rtc.c','Check_RTC_BKUP', '  if (HAL_RTCEx_BKUPRead(&hrtc, RTC_BKP_DR0) == 0x4C54U) {\n    if (HAL_RTCEx_SetWakeUpTimer_IT(&hrtc, 2047U, RTC_WAKEUPCLOCK_RTCCLK_DIV16) != HAL_OK) Error_Handler();\n    return;\n  }')
section('Core/Src/rtc.c','RTC_Init 2','  HAL_RTCEx_BKUPWrite(&hrtc, RTC_BKP_DR0, 0x4C54U);')
section('FATFS/Target/bsp_driver_sd.c','FirstSection','#include "main.h"')
section('FATFS/Target/bsp_driver_sd.c','1','  status = (HAL_GPIO_ReadPin(SD_DETECT_GPIO_Port, SD_DETECT_Pin) == GPIO_PIN_RESET) ? SD_PRESENT : SD_NOT_PRESENT;')
section('FATFS/Target/sd_diskio.c','enableScratchBuffer','#define ENABLE_SCRATCH_BUFFER')
section('FATFS/Target/sd_diskio.c','beforeFunctionSection','#include "sdio.h"\n#undef SD_TIMEOUT\n#define SD_TIMEOUT 3000U')
section('FATFS/Target/sd_diskio.c','lastSection', 'void app_sd_transport_reset(void)\n{\n  if (hsd.State != HAL_SD_STATE_RESET) {\n    (void)HAL_SD_Abort(&hsd);\n    (void)HAL_SD_DeInit(&hsd);\n  }\n  if (SDQueueID != NULL) (void)osMessageQueueReset(SDQueueID);\n  Stat = STA_NOINIT;\n}')
# HAL_GPIO_EXTI callbacks later dispatch hints only; generated IRQ ownership remains CubeMX.
section('Core/Src/stm32f4xx_it.c','Includes','#include "app_platform.h"\n#include "app_logic_stm32.h"')
section('Core/Src/stm32f4xx_it.c','DMA2_Stream5_IRQn 0','  if (app_logic_dma_irq()) return;')
for tag,code in [('HardFault',0xF010),('MemoryManagement',0xF011),('BusFault',0xF012),('UsageFault',0xF013)]:
    section('Core/Src/stm32f4xx_it.c',tag+'_IRQn 0',f'  app_platform_fault({code}U);')
# CubeMX生成的CDC初始化保留；通过局部注册适配器安装CDC+HID复合类。
section('USB_DEVICE/App/usb_device.c','Includes','#include "app_usb_stm32.h"\n#include "app_usb_power_stm32.h"\n#define USBD_RegisterClass app_usb_register_class\n#define Error_Handler app_usb_power_init_failed')
section('USB_DEVICE/App/usb_device.c','USB_DEVICE_Init_PreTreatment','  /* 早期枚举与RTOS默认任务共享同一次初始化。 / Early boot and RTOS share one USB instance. */\n  if (!app_usb_power_usb_init_begin()) return;')
section('USB_DEVICE/App/usb_device.c','USB_DEVICE_Init_PostTreatment','  app_usb_power_usb_init_end();')
section('USB_DEVICE/Target/usbd_conf.c','Includes','''#include "app_usb_power_stm32.h"
/* ZH: 仅本生成文件调用适配器；库内部仍调用真实HAL/USBD函数。
 * EN: Redirect this generated bridge only, never the vendor implementation. */
HAL_StatusTypeDef app_usb_power_pcd_init(PCD_HandleTypeDef *pcd);
HAL_StatusTypeDef app_usb_power_pcd_start(PCD_HandleTypeDef *pcd);
HAL_StatusTypeDef app_usb_power_pcd_stop(PCD_HandleTypeDef *pcd);
HAL_StatusTypeDef app_usb_power_pcd_deinit(PCD_HandleTypeDef *pcd);
USBD_StatusTypeDef app_usb_power_bus_reset(USBD_HandleTypeDef *device);
USBD_StatusTypeDef app_usb_power_bus_suspend(USBD_HandleTypeDef *device);
USBD_StatusTypeDef app_usb_power_bus_resume(USBD_HandleTypeDef *device);
USBD_StatusTypeDef app_usb_power_bus_disconnect(USBD_HandleTypeDef *device);
#define HAL_PCD_Init app_usb_power_pcd_init
#define HAL_PCD_Start app_usb_power_pcd_start
#define HAL_PCD_Stop app_usb_power_pcd_stop
#define HAL_PCD_DeInit app_usb_power_pcd_deinit
#define USBD_LL_Reset app_usb_power_bus_reset
#define USBD_LL_Suspend app_usb_power_bus_suspend
#define USBD_LL_Resume app_usb_power_bus_resume
#define USBD_LL_DevDisconnected app_usb_power_bus_disconnect
/* 初次枚举可能先挂起；保持PHY时钟，不进入STOP。 / Keep PHY alive before enumeration. */
#undef __HAL_PCD_GATE_PHYCLOCK
#define __HAL_PCD_GATE_PHYCLOCK(handle) ((void)(handle))''')
section('USB_DEVICE/Target/usbd_conf.h','INCLUDE','/* 每单位2mA，配置描述符申请500mA。 / bMaxPower units are 2mA. */\n#define USBD_MAX_POWER 250U')
section('USB_DEVICE/App/usbd_cdc_if.c','INCLUDE','#include "app_console_stm32.h"')
section('USB_DEVICE/App/usbd_cdc_if.c','3','  USBD_CDC_SetTxBuffer(&hUsbDeviceFS, UserTxBufferFS, 0);\n  USBD_CDC_SetRxBuffer(&hUsbDeviceFS, UserRxBufferFS);\n  app_console_usb_reset(true);\n  return USBD_OK;')
section('USB_DEVICE/App/usbd_cdc_if.c','4','  app_console_usb_reset(false);\n  return USBD_OK;')
section('USB_DEVICE/App/usbd_cdc_if.c','6','  app_console_usb_receive(Buf, *Len);\n  USBD_CDC_SetRxBuffer(&hUsbDeviceFS, Buf);\n  USBD_CDC_ReceivePacket(&hUsbDeviceFS);\n  return USBD_OK;')
# 此配置没有末尾USER块；只接受已知Cube默认值或产品值，拒绝覆盖第三种用户配置。
usb_config=ROOT/'USB_DEVICE/Target/usbd_conf.h'
usb_text=STAGED.get(usb_config,usb_config.read_text(encoding='utf-8-sig'))
pattern=r'(#define\s+USBD_MAX_NUM_INTERFACES\s+)([0-9]+U)'
match=re.search(pattern,usb_text)
if not match or match[2] not in ('1U','3U'):raise RuntimeError('USB interface count changed; merge manually')
usb_text=re.sub(pattern,lambda m:m[1]+'3U',usb_text)
pattern=r'(#define\s+USBD_SELF_POWERED\s+)([0-9]+U)'
match=re.search(pattern,usb_text)
if not match or match[2] not in ('0U','1U'):raise RuntimeError('USB power attribute changed; merge manually')
STAGED[usb_config]=re.sub(pattern,lambda m:m[1]+'0U',usb_text)
project = ROOT/'MDK-ARM/Lora_terminal.uvprojx'
tree = ET.parse(project)
for target in tree.findall('./Targets/Target'):
    groups = target.find('Groups')
    for group in list(groups):
        if (group.findtext('GroupName') or '').startswith('Product::'): groups.remove(group)
    for folder in ['Application/Domain','Application/Runtime','Application/Services','Application/Presentation','Platform/STM32','Shared','ThirdParty/Monocypher']:
        group=ET.SubElement(groups,'Group'); ET.SubElement(group,'GroupName').text='Product::'+folder
        files=ET.SubElement(group,'Files')
        for file in sorted((ROOT/folder).rglob('*.c')):
            if folder=='Shared' and file.name not in ('boot_ab.c','update_format.c'):continue
            item=ET.SubElement(files,'File'); ET.SubElement(item,'FileName').text=file.name
            ET.SubElement(item,'FileType').text='1'; ET.SubElement(item,'FilePath').text='../'+file.relative_to(ROOT).as_posix()
    includes=target.find('./TargetOption/TargetArmAds/Cads/VariousControls/IncludePath')
    paths=(includes.text or '').split(';')
    for folder in ['Application/Contracts/include','Application/Domain/include','Platform/STM32/include','Platform/STM32/ScreenDriver/Inc','Shared','ThirdParty/Monocypher']:
        value='../'+folder
        if value not in paths:paths.append(value)
    includes.text=';'.join(paths)
    target.find('./TargetOption/TargetArmAds/Cads/uC99').text='1'
    linker = target.find('./TargetOption/TargetArmAds/LDads')
    linker.find('umfTarg').text='0'
    linker.find('ScatterFile').text='../Build/Linker/development.sct'
ET.indent(tree, space='  ')
# 所有锚点及用户编辑检查通过后才提交，避免中途失败留下半套接入。
for path, text in STAGED.items():
    if path.read_text(encoding='utf-8-sig') != text: path.write_text(text, encoding='utf8')
tree.write(project, encoding='utf-8', xml_declaration=True)
STATE_FILE.parent.mkdir(parents=True, exist_ok=True)
STATE_FILE.write_text(json.dumps(NEXT_STATE, indent=2), encoding='utf8')
print('CubeMX USER blocks and Product groups integrated.')
