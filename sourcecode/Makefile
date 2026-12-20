CC      = i686-elf-gcc
AS      = i686-elf-as
CFLAGS  = -ffreestanding -O2 -g -Wall -Wextra -std=gnu11 -fno-stack-protector -fno-pic -fno-asynchronous-unwind-tables -fno-tree-loop-distribute-patterns -MMD -MP
LDFLAGS = -T linker.ld -ffreestanding -O2 -nostdlib -Wl,--no-warn-rwx-segments

# boot.o first so the multiboot header lands early in the binary
OBJ = boot.o $(filter-out boot.o,$(patsubst %.s,%.o,$(wildcard *.s)) $(patsubst %.c,%.o,$(wildcard *.c)))

DISPLAY_BACKEND ?= gtk
QEMU = qemu-system-i386

kernel.bin: $(OBJ) linker.ld
	$(CC) $(LDFLAGS) -o $@ $(OBJ) -lgcc

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.s
	$(AS) $< -o $@

-include $(wildcard *.d)

iso: kernel.bin grub.cfg
	mkdir -p isodir/boot/grub
	cp kernel.bin isodir/boot/kernel.bin
	cp grub.cfg isodir/boot/grub/grub.cfg
	grub-mkrescue -o os.iso isodir

run: kernel.bin
	$(QEMU) -kernel kernel.bin -display $(DISPLAY_BACKEND) -serial stdio

# terminal-only: VGA text in curses, serial goes to a file (tail -f serial.log)
run-curses: kernel.bin
	$(QEMU) -kernel kernel.bin -display curses -serial file:serial.log

run-iso: iso
	$(QEMU) -cdrom os.iso -display $(DISPLAY_BACKEND) -serial stdio

debug: kernel.bin
	$(QEMU) -kernel kernel.bin -display $(DISPLAY_BACKEND) -serial stdio -d int,cpu_reset -D qemu.log -no-reboot -no-shutdown

clean:
	rm -rf *.o *.d kernel.bin os.iso isodir qemu.log serial.log

.PHONY: iso run run-curses run-iso debug clean