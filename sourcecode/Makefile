CC      = i686-elf-gcc
AS      = i686-elf-as
CFLAGS  = -ffreestanding -O2 -g -Wall -Wextra -std=gnu11 -fno-stack-protector -fno-pic -fno-asynchronous-unwind-tables -fno-tree-loop-distribute-patterns
LDFLAGS = -T linker.ld -ffreestanding -O2 -nostdlib

OBJ = $(patsubst %.s,%.o,$(wildcard *.s)) $(patsubst %.c,%.o,$(wildcard *.c))

kernel.bin: $(OBJ) linker.ld
	$(CC) $(LDFLAGS) -o $@ $(OBJ) -lgcc

%.o: %.c kernel.h
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.s
	$(AS) $< -o $@

iso: kernel.bin grub.cfg
	mkdir -p isodir/boot/grub
	cp kernel.bin isodir/boot/kernel.bin
	cp grub.cfg isodir/boot/grub/grub.cfg
	grub-mkrescue -o os.iso isodir

run: kernel.bin
	qemu-system-i386 -kernel kernel.bin -serial stdio

run-iso: iso
	qemu-system-i386 -cdrom os.iso -serial stdio

debug: kernel.bin
	qemu-system-i386 -kernel kernel.bin -serial stdio -d int,cpu_reset -D qemu.log -no-reboot

clean:
	rm -rf *.o kernel.bin os.iso isodir qemu.log

.PHONY: iso run run-iso debug clean