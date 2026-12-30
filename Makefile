# Manic Miner per PSP. Da Windows: build.bat
FILES  := $(basename $(notdir $(wildcard src/*.c)))
BUILD  := build/gioco
OUT    := out/PSP/GAME/MANICMINER

# Prova automatica: make PROVA=1500 compila build/prova/out/EBOOT.PBP, che gioca da solo per 1500 interrupt (vedi src/psp.c)
ifdef PROVA
BUILD := build/prova$(LENTO)
OUT   := $(BUILD)/out
endif

OBJS   := $(FILES:%=$(BUILD)/%.o)
CFLAGS := -O2 -G0 -g -Wall -Wextra -std=gnu23 $(if $(PROVA),-DPROVA=$(PROVA)) $(if $(LENTO),-DLENTO=$(LENTO))
LIBS   := -lpspgu -lpspaudio -lpsppower

BUILD_PRX       := 1
TARGET          := $(BUILD)/manicminer
PSP_EBOOT       := $(OUT)/EBOOT.PBP
PSP_EBOOT_SFO   := $(BUILD)/PARAM.SFO
PSP_EBOOT_TITLE := Manic Miner
PSP_EBOOT_ICON  := grafica/ICON0.PNG
EXTRA_TARGETS   := $(PSP_EBOOT)

# Cambia solo quando cambiano le opzioni, per esempio PROVA: allora si ricompila tutto
$(shell mkdir -p $(BUILD) $(OUT); echo '$(CFLAGS)' | cmp -s - $(BUILD)/opzioni || echo '$(CFLAGS)' > $(BUILD)/opzioni)

PSPSDK := $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak

$(BUILD)/%.o: src/%.c Makefile $(BUILD)/opzioni
	$(CC) -MMD -MP $(CFLAGS) -c $< -o $@

-include $(wildcard $(BUILD)/*.d)
