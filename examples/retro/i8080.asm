 ; NASM data directives emit the common Intel 8080 / Z80 instruction subset.
org 0100h
db 021h
dw commands             ; LXI H,commands
db 011h
dw 6000h                ; LXI D,framebuffer
db 0afh                 ; XRA A
clear:
db 012h,01ch            ; STAX D / INR E
db 0c2h
dw clear                ; JNZ clear
next:
db 07eh,0b7h            ; MOV A,M / ORA A
db 0cah
dw done                 ; JZ done
db 023h,05eh,023h       ; INX H / MOV E,M / INX H
db 01ah,0a6h,023h,0b6h  ; LDAX D / ANA M / INX H / ORA M
db 012h,023h,0c3h       ; STAX D / INX H / JMP next
dw next
done:
db 0c9h                 ; RET
commands: incbin "scene.bin"
