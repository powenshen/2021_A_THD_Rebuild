MSPM0_SDK_INSTALL_DIR ?= C:/ti/mspm0_sdk_2_10_00_04
SYSCONFIG_TOOL ?= C:/ti/sysconfig_1.28.0/sysconfig_cli.bat
TICLANG_ARMCOMPILER ?= C:/ti/ccs/ccs/tools/compiler/ti-cgt-armllvm_5.1.1.LTS

include $(MSPM0_SDK_INSTALL_DIR)/imports.mak

CC = "$(TICLANG_ARMCOMPILER)/bin/tiarmclang"
LNK = "$(TICLANG_ARMCOMPILER)/bin/tiarmclang"

NAME = thd_measure
PROJECT_DIR = ..
USER_DIR = ../../user
GEN_DIR = ../generated
SYSCFG_FILE = ../syscfg/thd_measure.syscfg

SYSCFG_CMD_STUB = "$(SYSCONFIG_TOOL)" --compiler ticlang --product "$(MSPM0_SDK_INSTALL_DIR)/.metadata/product.json"
SYSCFG_FILES := $(shell $(SYSCFG_CMD_STUB) --listGeneratedFiles --listReferencedFiles --output $(GEN_DIR) $(SYSCFG_FILE))
SYSCFG_C_FILES = $(filter %.c,$(SYSCFG_FILES))
SYSCFG_H_FILES = $(filter %.h,$(SYSCFG_FILES))
SYSCFG_OPT_FILES = $(filter %.opt,$(SYSCFG_FILES))

V := @
ifeq ($(VERBOSE), 1)
  V :=
endif

APP_SOURCES = \
    $(PROJECT_DIR)/thd_measure.c \
    $(USER_DIR)/app/thd_app.c \
    $(USER_DIR)/algorithm/thd_algorithm.c \
    $(USER_DIR)/algorithm/window.c \
    $(USER_DIR)/output/thd_output.c \
    $(USER_DIR)/output/thd_mobile_json.c \
    $(USER_DIR)/output/thd_display.c \
    $(USER_DIR)/drivers/ad9851/ad9851.c \
    $(USER_DIR)/drivers/ssd1309_i2c/ssd1309_i2c.c \
    $(USER_DIR)/platform/mspm0g3507/mspm0_platform.c

OBJECTS = \
    $(patsubst %.c,%.obj,$(notdir $(APP_SOURCES))) \
    $(patsubst %.c,%.obj,$(notdir $(SYSCFG_C_FILES)))

# Do not inherit host/conda CFLAGS such as -fstack-protector or x86 linker flags.
CFLAGS :=
LFLAGS :=

CFLAGS += \
    -I$(PROJECT_DIR) \
    -I$(GEN_DIR) \
    -I$(USER_DIR)/app \
    -I$(USER_DIR)/algorithm \
    -I$(USER_DIR)/output \
    -I$(USER_DIR)/drivers/ad9851 \
    -I$(USER_DIR)/drivers/ssd1309_i2c \
    -I$(USER_DIR)/platform/mspm0g3507 \
    $(addprefix @,$(SYSCFG_OPT_FILES)) \
    -O2 \
    @$(GEN_DIR)/device.opt \
    "-I$(MSPM0_SDK_INSTALL_DIR)/source/third_party/CMSIS/Core/Include" \
    "-I$(MSPM0_SDK_INSTALL_DIR)/source/third_party/CMSIS/DSP/Include" \
    "-I$(MSPM0_SDK_INSTALL_DIR)/source" \
    -gdwarf-3 \
    -mcpu=cortex-m0plus \
    -march=thumbv6m \
    -mfloat-abi=soft \
    -mthumb \
    -Wall

LFLAGS += \
    "$(GEN_DIR)/device.cmd.genlibs" \
    "-L$(MSPM0_SDK_INSTALL_DIR)/source" \
    "$(GEN_DIR)/device_linker.cmd" \
    "-Wl,-m,$(NAME).map" \
    -Wl,--rom_model \
    -Wl,--warn_sections \
    "-L$(TICLANG_ARMCOMPILER)/lib" \
    -llibc.a

all: $(NAME).out

.INTERMEDIATE: syscfg
$(SYSCFG_FILES): syscfg
	@ echo generation complete

syscfg: $(SYSCFG_FILE)
	@ echo Generating configuration files...
	$(V) $(SYSCFG_CMD_STUB) --output $(GEN_DIR) $<

define C_RULE
$(basename $(notdir $(1))).obj: $(1) $(SYSCFG_H_FILES)
	@ echo Building $$@
	$(V) $(CC) $(CFLAGS) -c $$< -o $$@
endef

$(foreach c_file,$(APP_SOURCES),$(eval $(call C_RULE,$(c_file))))
$(foreach c_file,$(SYSCFG_C_FILES),$(eval $(call C_RULE,$(c_file))))

$(NAME).out: $(OBJECTS)
	@ echo Linking $@
	$(V) $(LNK) -Wl,-u,_c_int00 $(OBJECTS) $(LFLAGS) -o $(NAME).out

clean:
	@ echo Cleaning...
	$(V) $(RM) $(OBJECTS) > $(DEVNULL) 2>&1
	$(V) $(RM) $(NAME).out > $(DEVNULL) 2>&1
	$(V) $(RM) $(NAME).map > $(DEVNULL) 2>&1
