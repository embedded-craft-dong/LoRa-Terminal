                ; Assert PE9 before SystemInit, C data initialization, or HAL.
                ; No RAM globals or clock setup are required for these writes.
                LDR     R0, =0x40023830       ; RCC_AHB1ENR
                LDR     R1, [R0]
                ORR     R1, R1, #0x10        ; Enable GPIOE only
                STR     R1, [R0]
                LDR     R1, [R0]             ; Peripheral clock readback delay
                LDR     R0, =0x40021018       ; GPIOE_BSRR
                MOV     R1, #0x200
                STR     R1, [R0]             ; Preload PE9 high before output mode
                LDR     R0, =0x40021004       ; GPIOE_OTYPER
                LDR     R1, [R0]
                BIC     R1, R1, #0x200       ; PE9 push-pull, preserve other pins
                STR     R1, [R0]
                LDR     R0, =0x40021000       ; GPIOE_MODER
                LDR     R1, [R0]
                BIC     R1, R1, #0xC0000
                ORR     R1, R1, #0x40000     ; PE9 output, preserve other pins
                STR     R1, [R0]
                DSB
