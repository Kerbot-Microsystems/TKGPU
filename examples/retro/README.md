# TKGPU retro raster examples

The host encodes clipped rectangles into a 64 × 32 monochrome surface. These standalone assembly examples render a trusted byte stream. They do not run the Tcl interpreter.

Build scene.c with a C99 compiler. Run it with one rectangle per line (x, y, width, height, on), using spaces between integers. It writes scene.bin. A zero byte ends the stream. Each record contains 1, byte offset, keep mask and ink. Pixels are packed MSB first.

- DOS with VGA: assemble with `nasm -f bin dos.asm -o TKGPU16.COM`. Press a key to exit.
- 8080 and Z80: `nasm -f bin i8080.asm -o i8080.bin`. Load and call at 0100h.
- 6502: assemble m6502.asm at 0800h and load scene.bin at 1000h. Zero page F0/F1 is scratch.

Keep the code and data below 6000h. The framebuffer occupies 6000h–60FFh. The 8-bit host supplies the display. Emulator checks compared 11 scenes per CPU. The DOS test compared VGA memory with simulated BIOS calls. No physical hardware or Win16 validation is implied.
