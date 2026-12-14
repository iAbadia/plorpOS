SRC = ../src
FLAGS = -std=gnu11 -Wall -Wextra -Werror -Os -I$(SRC)
COMMON = player.c commands.c $(SRC)/rajson.c
monitor: monitor.c $(COMMON) player.h
	$(CC) $(FLAGS) monitor.c $(COMMON) -o $@
check: tests.c $(COMMON) player.h
	$(CC) $(FLAGS) tests.c $(COMMON) -o tests
	./tests
arm:
	docker run --rm -v "$(abspath ..):/work" -w /work/spotify tortos-toolchain aarch64-linux-gnu-gcc $(FLAGS) monitor.c $(COMMON) -o monitor-arm64
.PHONY: check arm

include ui.mk

menu-test:
	$(CC) -DPLATFORM_ROTATE -I$(SRC) ../tools/spotify-menu-check.c $(SRC)/wifi_menu.c -o menu-test
	./menu-test
test: check monitor menu-test preview
	SDL_VIDEODRIVER=dummy ./now --test
	python3 test_library.py
	python3 test_cache.py
	sh dispatch-test.sh
	sh refresh-test.sh
.PHONY: menu-test test
