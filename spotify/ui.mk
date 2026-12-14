UI = -D_GNU_SOURCE now.c $(COMMON) -lSDL2_image -lSDL2_ttf -lSDL2 -lm -l:libcrypto.so.3
SYS = ../sysroot-rotate/usr
preview:
	$(CC) $(FLAGS) -I/usr/include/SDL2 $(UI) -o now
	SDL_VIDEODRIVER=dummy ./now --preview
rotate-ui:
	docker run --rm -v "$(abspath ..):/work" -w /work/spotify tortos-toolchain aarch64-linux-gnu-gcc $(FLAGS) -I$(SYS)/include/SDL2 -I$(SYS)/include/aarch64-linux-gnu -I$(SYS)/include -L$(SYS)/lib -Wl,--allow-shlib-undefined $(UI) -o now-arm64
.PHONY: preview rotate-ui
