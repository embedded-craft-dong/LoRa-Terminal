"""Single source inventory for production and isolated boot builds."""
def extend(root, includes, sources):
    usb=root/'Middlewares/ST/STM32_USB_Device_Library'
    includes += [usb/'Core/Inc',usb/'Class/CDC/Inc']
    sources += [root/'Bootloader/Src/boot_board.c',root/'Bootloader/Src/boot_usb.c']
    sources += [usb/'Core/Src'/name for name in ['usbd_core.c','usbd_ctlreq.c','usbd_ioreq.c']]
    sources += [usb/'Class/CDC/Src/usbd_cdc.c']
    sources += [root/'Drivers/STM32F4xx_HAL_Driver/Src'/name for name in
                ['stm32f4xx_hal_pcd.c','stm32f4xx_hal_pcd_ex.c','stm32f4xx_ll_usb.c']]
