cpu 8086
org 100h
cld
push cs
pop ds
push ds
pop es
mov si,commands
call render
mov ax,13h
int 10h
mov ax,0a000h
mov es,ax
mov di,36*320+32
mov si,6000h
mov bp,32
.row:
mov dx,4
.repeat:
push si
mov bx,8
.byte:
lodsb
mov ah,al
mov cx,8
.pixel:
shl ah,1
sbb al,al
and al,11
stosb
stosb
stosb
stosb
loop .pixel
dec bx
jnz .byte
add di,64
pop si
dec dx
jnz .repeat
add si,8
dec bp
jnz .row
xor ah,ah
int 16h
mov ax,3
int 10h
mov ax,4c00h
int 21h
; DS:SI points at trusted, terminated byte-mask commands.
render:
mov di,6000h
xor ax,ax
mov cx,128
rep stosw
xor bx,bx
.next:
lodsb
or al,al
jz .done
lodsb
mov bl,al
lodsb
and al,[bx+6000h]
mov dl,al
lodsb
or al,dl
mov [bx+6000h],al
jmp .next
.done:
ret
commands: incbin "scene.bin"
