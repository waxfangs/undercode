.RECIPEPREFIX = >
CC     ?= gcc
CFLAGS ?= -O2
CFLAGS += -Wall -Wextra -Wno-format-truncation -std=gnu99 -D_GNU_SOURCE
SDLCFG ?= sdl2-config
SRC = main.c world.c fly.c sky.c voice.c species.c play.c sliver.c voyage.c codes.c scan.c keep.c about.c moods.c qr.c gfx.c par.c input.c light.c linemix.c volkeys.c battery.c log.c
HDR = $(wildcard *.h)
SDLINC ?= $(shell $(SDLCFG) --cflags)
SDLLIB ?= $(shell $(SDLCFG) --libs)

undercode: $(SRC) $(HDR)
> $(CC) $(CFLAGS) $(SDLINC) -o $@ $(SRC) $(SDLLIB) -lpthread -lm

# the Brick Pro's own system: copy the Apps folder onto the SD card. KIT: where TrimUI's own toolchain and SDK are unpacked
KIT ?= ../kit
brick:
> $(MAKE) -B undercode CC=$(KIT)/tc/aarch64-linux-gnu-7.5.0-linaro/bin/aarch64-linux-gnu-gcc CFLAGS="-O3 -ffast-math -mcpu=cortex-a53" SDLINC="-I$(KIT)/sdk/usr/include/SDL2" SDLLIB="-L$(KIT)/sdk/usr/lib -lSDL2 -Wl,--allow-shlib-undefined"
> rm -rf dist && mkdir -p dist/Apps/UNDERCODE
> cp -r undercode README.txt licenses trimui/launch.sh trimui/sound.sh trimui/config.json trimui/icon.png trimui/controls.cfg dist/Apps/UNDERCODE/
> chmod +x dist/Apps/UNDERCODE/undercode dist/Apps/UNDERCODE/*.sh

# the whole app with everything around it pretended (test/rehearsal)
rehearse: $(SRC) $(HDR) test/rehearsal/run.c
> $(CC) -g -O1 -fsanitize=address,undefined -Wall -Wextra -Wno-format-truncation -std=gnu99 -D_GNU_SOURCE -DWAND_TEST -Itest/rehearsal -o $@ $(filter-out input.c,$(SRC)) test/rehearsal/run.c -lpthread -lm
clean:
> rm -rf undercode dist rehearse
.PHONY: brick clean
