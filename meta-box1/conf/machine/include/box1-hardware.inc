# SPDX-License-Identifier: MIT
# This distro currently supports only raspberrypi0-2w-64.
DISABLE_VC4GRAPHICS = "1"
MACHINE_FEATURES_OPTED_OUT:append = " bluetooth alsa screen touchscreen vc4graphics"

ENABLE_UART = "1"
# Explicit virtual-console target prevents the base DT stdout-path=serial0
# from selecting the modem UART as Linux's implicit console.
CMDLINE_SERIAL = "console=tty1"
CMDLINE_KGDB = ""
SERIAL_CONSOLES = ""
SERIAL_CONSOLES_CHECK = ""
ENABLE_KGDB = "0"
RPI_USE_U_BOOT = "0"

ENABLE_I2C = "1"
ENABLE_SPI_BUS = "1"
ENABLE_DWC2_HOST = "1"
ENABLE_DWC2_PERIPHERAL = "0"
ENABLE_DWC2_OTG = "0"

# The BSP's default deployed list does not include spi0-1cs.
RPI_KERNEL_DEVICETREE_OVERLAYS:append = " overlays/spi0-1cs.dtbo"

# Keep the external SD on SPI1 disabled until the socket is ready. Do not also load
# spi1-1cs: this project supplies an MMC node instead of spidev on SPI1 CS0.
# Comma-separated firmware overrides, e.g. mode_a=12,mode_b=13
BOX1_GPIO_PARAMS ?= ""
BOX1_ENABLE_SD_SPI ?= "0"
BOX1_ENABLE_DS3231 ?= "0"
RPI_EXTRA_CONFIG:append = "\n[all]\ndtoverlay=disable-bt\ndtoverlay=spi0-1cs\ndtparam=i2c_arm_baudrate=100000\ndtoverlay=box1-gpio${@',' + d.getVar('BOX1_GPIO_PARAMS') if d.getVar('BOX1_GPIO_PARAMS') else ''}\n"
RPI_EXTRA_CONFIG:append = "${@r'dtoverlay=box1-sd-spi\n' if d.getVar('BOX1_ENABLE_SD_SPI') == '1' else ''}"
RPI_EXTRA_CONFIG:append = "${@r'dtoverlay=i2c-rtc,ds3231\n' if d.getVar('BOX1_ENABLE_DS3231') == '1' else ''}"
