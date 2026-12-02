"""Write the source-first reading route and a complete, classified file inventory."""
from pathlib import Path
import json
import sys
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'Tools/Learning'))
from common import module, functions

STAGES = [
 ('01 工程配置和实际启动入口', ['Lora_terminal.ioc','app_board_config','main.h','FreeRTOSConfig','main.c','freertos','app_runtime','app_platform.h','app_platform_stm32'], '从main的用户接入点进入默认任务，再进入运行时任务创建。读到调用先记住入口，下面按功能把实现补齐。'),
 ('02 健康监督、故障与看门狗', ['app_health','app_boot_health','app_watchdog','product_watchdog'], '回到runtime的监督循环，逐项看哪些任务要报告进度、什么时候允许喂狗、什么情况下复位。'),
 ('03 实体输入、旋钮和振动', ['app_input','key_mapping','app_feedback'], '按键状态结构→去抖更新→输入任务→事件队列→振动请求/推进；结合runtime_receive找到事件的消费者。'),
 ('04 屏幕、触摸和UI主循环', ['screen_config','screen_delay','screen_bus','ili9341_dma','ft6336_dma','app_display','app_ui.c','app_font','app_cjk_bits'], '配置→总线→设备驱动→平台适配→UI任务。字模数组只在理解font索引方式后查看，不从第一个常量开始背。'),
 ('05 SD存储、文件邮箱与设置', ['app_storage','app_journal','app_preferences','app_settings','app_media','app_r565','app_ui_media','app_wav'], '先理解请求/回复的所有权，再追提交、执行、取回、代次检查；随后读双副本设置和图片读取。'),
 ('06 I2C、传感器、电量、测量与旋转', ['app_i2c','app_sensors','app_sensor_service','app_battery','app_measure','app_orientation','app_logic','app_ui_measure'], '平台DMA完成与错误回调→服务采样→领域解码→界面快照。分别辨认原始寄存器、物理单位、UI单位。'),
 ('07 日期、RTC与桌面', ['app_datetime','app_clock','app_ui_desktop'], '日期校验/文本解析→RTC读写→桌面刷新；不要把字符串解析当成已经网络校时。'),
 ('08 音频录制、播放与分析', ['app_audio','audio_envelope','audio_insight'], '接口→平台缓冲→中断完成计数→音频服务→播放状态机。重点在DMA还在使用哪半块，以及文件写入是否完成。'),
 ('09 Wi-Fi、LoRa、云端请求与天气', ['app_serial','app_wifi','app_radio','app_http_at','http_stream','mini_json','app_weather','app_web_text','app_links','app_cloud','app_weather_cache','app_ui_links','app_upload_source'], '先字节收发，再协议组帧，再连接状态，最后HTTPS/天气/问答作业与页面。接口成功通常只是接受请求。'),
 ('10 LoRa文件、消息与传输', ['app_transfer','app_file_radio','app_mail'], '跟踪同一个传输ID的提交、确认、重试、写盘与取消，不只看正常收到数据的分支。'),
 ('11 USB、电脑配套、触控板与键盘', ['app_console','app_companion','app_hid','app_usb','touchpad','app_ui_hid'], '先理解USB收到的是字节/报告，再读命令组装和业务分派。USB生成层在参考索引中按实际编译文件定位。'),
 ('12 个人工具、笔记、阅读与小游戏', ['app_personal','app_note_export','app_life','life_core','text_reader','app_text_page','pocket_tools','shortcut_config','tilt_game','digit_model','digit_weights','app_ui_personal','app_ui_reader','app_ui_life','app_ui_tools'], '每项按数据结构→纯算法→存储/服务→UI读。模型权重是数据，先读推理的维度、缩放和索引。'),
 ('13 日志、诊断页面与可观测性', ['app_log','app_ui_monitor'], '看故障/资源信息从哪里产生、何时保存、界面读取的是历史值还是实时值。'),
 ('14 电源管理与任务静默握手', ['power_policy','app_power'], '把前面六业务任务串起来读：请求→epoch→ACK→超时取消或STOP→唤醒恢复，逐个检查资源是否仍在被使用。'),
 ('15 升级格式、A/B槽和Bootloader', ['update_format','update_public_key','boot_ab','app_update','app_ui_update','app_boot_stm32','boot_main'], '先镜像格式与验签，再安装提交字与试运行计数，再读应用确认；最后回到Bootloader跳转看整个启动闭环。公钥可读，私钥不进入阅读材料。'),
]
CODE_EXT = {'.c','.h','.inc','.py','.s','.S','.ioc','.sct','.ld','.uvprojx','.uvoptx'}
PRODUCT_ROOTS = {'Application','Platform','Shared','Bootloader'}


def feature(p):
    rel=p.relative_to(ROOT).as_posix();name=p.name;stem=p.stem
    for i,(_,keys,_) in enumerate(STAGES):
        for j,key in enumerate(keys):
            if name==key or stem==key or stem.startswith(key+'_'):
                return i,j
    return len(STAGES),0


def main():
    docs=ROOT/'Docs';docs.mkdir(exist_ok=True)
    inline_path=docs/'CloseReading/inline_manifest.json'
    inline=json.loads(inline_path.read_text(encoding='utf-8'))['files']
    # Inventory names only; never read secrets, binaries, caches or build products.
    files=[]
    skipped={'Build','Output','Objects','Listings','RTE','out','__pycache__','.git','.private','.keil-port-tool','PackageCheck'}
    output_names={'代码阅读顺序.txt','工程文件阅读索引.txt','reading_order_manifest.json'}
    for p in ROOT.rglob('*'):
        if not p.is_file():continue
        rel=p.relative_to(ROOT)
        if any(x in skipped for x in rel.parts) or p.name in output_names:continue
        if rel.parts[:2]==('Docs','CloseReading') and (len(rel.parts)>2 and rel.parts[2]=='逐行旁注'):continue
        if p.suffix.lower() in {'.o','.d','.axf','.map','.lst','.lnp','.crf','.dep','.iex','.tra','.htm','.log','.build_log'}:continue
        if '.bak' in p.name or '.uvguix.' in p.name:continue
        files.append(p)
    receiver_owned={'main','rx_board','rx_file','rx_store','rx_ram','rx_player','rx_ui','codec_output','platform','touch','touch_math','panel_bus'}
    product=[p for p in files if p.suffix in {'.c','.h','.inc'} and (p.relative_to(ROOT).parts[0] in PRODUCT_ROOTS or (p.relative_to(ROOT).parts[0]=='Receiver_F407' and p.stem in receiver_owned and 'Tests' not in p.parts))]
    product += [ROOT/'Lora_terminal.ioc',ROOT/'Core/Inc/main.h',ROOT/'Core/Inc/FreeRTOSConfig.h',ROOT/'Core/Src/main.c',ROOT/'Core/Src/freertos.c']
    product=sorted(set(product),key=lambda p:(*feature(p),0 if p.suffix=='.h' else 1,p.as_posix()))
    lines=['Lora_terminal：直接打开源码的逐文件阅读顺序',
           '工程根目录：'+ROOT.as_posix(),'',
           '这不是学习计划。按下面编号打开现有文件，在编辑器里读代码及其行末注释。',
           '同一功能先读.h确定数据结构和接口，再读.c中的实际实现；函数排在文件前面不代表先执行。',
           '遇到调用，可跳到定义读完再返回调用点；本文件顺序用于补齐知识依赖，不假装是CPU逐行执行顺序。',
           'Core等生成文件只精读USER CODE中的产品接入；生成外设配置用于核对硬件。',
           '注意：只有标“已加行旁注”的文件已经加入本批逐行说明。完整文件阅读目录不等于每个文件已经注释完成。',
           '全量第三方、配置、资源和历史脚本另见同目录《工程文件阅读索引.txt》，不把它们偷偷混作产品业务代码。','']
    count=0;ordered=[]
    for stage in range(len(STAGES)+1):
        selected=[p for p in product if feature(p)[0]==stage]
        if not selected:continue
        title,_,why=STAGES[stage] if stage<len(STAGES) else ('16 其他产品支持文件',[],'此处列出未归入以上功能链的产品源码，不遗漏接口或支持文件。')
        lines.extend(['='*60,title,why,''])
        for p in selected:
            count+=1;rel=p.relative_to(ROOT).as_posix();ordered.append(rel)
            import hashlib
            status='尚未完成逐行旁注'
            if rel in inline:
                status=(f"已加行旁注：{inline[rel]['inline_notes']}行" if hashlib.sha256(p.read_bytes()).hexdigest()==inline[rel].get('after_sha256') else '已有历史旁注，但源码已变化，需重新核对；未重新绑定哈希')
            if p.parts[-2:] in [('Inc','main.h'),('Inc','FreeRTOSConfig.h')]:status='CubeMX生成配置参考，仅用户区域适用手写注释要求'
            if p.suffix=='.ioc':status='CubeMX配置文件，按外设/DMA/RTOS字段核对，不作为C语句注释'
            role=module(p)[0] if p.suffix in {'.c','.h','.inc'} else 'CubeMX硬件/中间件配置入口'
            lines.extend([f'{count:03d}. {rel}',f'     {role}；{status}',f'     {p.as_posix()}'])
    support=[p for p in files if p.suffix in CODE_EXT and p.relative_to(ROOT).parts[0] in {'Tools','Tests','ESP32'}]
    lines.extend(['','='*60,'17 主机测试、构建、发布及ESP32支持文件','产品代码读完后用相应test对照正常输入与失败输入；测试和打包工具在电脑上运行。', 'ESP32/vendor内文件保留其供应商归属，不把目录中的所有文件当作STM32用户代码。',''])
    for p in sorted(support,key=lambda p:({'Tests':0,'Tools':1,'ESP32':2}[p.relative_to(ROOT).parts[0]],p.as_posix())):
        rel=p.relative_to(ROOT).as_posix();count+=1;ordered.append(rel)
        lines.extend([f'{count:03d}. {rel}',f'     {p.as_posix()}'])
    lines.extend(['','阅读时如何理解“完整”：',f'本主线逐项列出{len(product)}个产品源码/启动配置文件，另列{len(support)}个测试及电脑端支持文件。',
                  '完整索引还包含生成代码、所带第三方源码、构建配置、资源、文档与历史迁移脚本。',
                  '编译产物、缓存、历史自动备份、私钥目录不属于逐行阅读对象，不展开其内容；原始旁注备份仅供回退。'])
    (docs/'代码阅读顺序.txt').write_text('\n'.join(lines)+'\n',encoding='utf-8-sig')
    project=ROOT/'MDK-ARM/Lora_terminal.uvprojx'
    referenced=set()
    for elem in ET.parse(project).findall('.//FilePath'):
        if elem.text:
            path=(project.parent/elem.text.replace('\\','/')).resolve()
            if path.is_relative_to(ROOT):referenced.add(path.relative_to(ROOT).as_posix())
    catalog=['工程文件完整阅读索引（文件名清单，不是另一个HTML教程）',
             '先按《代码阅读顺序.txt》读产品实现。本索引确保参考文件也有去处。',
             '“Keil列出”只说明当前uvprojx中出现此文件，不保证其条件编译分支本次启用。',
             '供应商附带的其他芯片/其他内核实现不需要全部顺序学习；定位当前目标用到的文件即可。',
             '排除：.git、.private、Build/Output/Objects/Listings/RTE/out、Python缓存、编译输出、自动备份与重复的逐行TXT副本。','']
    def category(p):
        top=p.relative_to(ROOT).parts[0]
        if p.relative_to(ROOT).as_posix() in ordered:return 'A 主线已列的用户产品/支持文件'
        if top in {'Core','FATFS','USB_DEVICE'}:return 'B CubeMX接入与外设生成文件：查USER区域、DMA配置和回调'
        if top in {'Drivers','Middlewares','KPS','ThirdParty'}:return 'C 第三方与芯片库：按调用查实现，不改其注释'
        if top in {'MDK-ARM','Bootloader'} or p.suffix in {'.ioc','.sct','.ld'}:return 'D 链接、启动与工程配置：核对栈、Flash槽和编译文件'
        if top=='Migration':return 'E 历史迁移材料：仅追溯，不要为了阅读直接运行修改脚本'
        if top in {'Assets','ESP32'}:return 'F 资源和ESP32固件：二进制不逐行读，查看对应生成工具/说明'
        if top=='Docs':return 'G 文档与检查报告：用于对照，不能代替当前源码'
        return 'H 其余工程文件：规则、工具和辅助配置'
    numbered=[]
    for group in sorted({category(p) for p in files}):
        catalog.extend(['='*60,group,''])
        for p in sorted((p for p in files if category(p)==group),key=lambda p:p.as_posix()):
            rel=p.relative_to(ROOT).as_posix();numbered.append(rel)
            use=' [Keil列出]' if rel in referenced else ''
            catalog.append(f'{len(numbered):04d}. {rel}{use}')
    assert len(numbered)==len(set(numbered))==len(files)
    assert set(ordered)<=set(numbered)
    (docs/'工程文件阅读索引.txt').write_text('\n'.join(catalog)+'\n',encoding='utf-8-sig')
    manifest={'main_order':ordered,'indexed_files':numbered,'product_count':len(product),'support_count':len(support),'index_count':len(files),'all_product_files_in_route':True}
    (docs/'reading_order_manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({k:manifest[k] for k in ('product_count','support_count','index_count')},ensure_ascii=False))


if __name__=='__main__':
    main()
