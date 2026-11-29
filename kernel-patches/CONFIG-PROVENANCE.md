# stallion-nura.config provenance (IN PROGRESS - build not yet linked)

Merge: arm64 defconfig (linux-omamobile ffd33b7dd) + derekross/omamobile
kernel/configs/omamobile.config (462-line donor fragment, unmodified) +
stallion fragment below, then olddefconfig + these adjustments:
- DEBUG_INFO_NONE (resource-bounded build box; not a functional change)
- SYSTEM_TRUSTED_KEYS/MODULE_SIG off (no openssl build deps policy choice;
  module signing is not part of the port's security story yet)
- LOCALVERSION=-nura-stallion
- BACKLIGHT_CLASS_DEVICE=y, DRM_EXYNOS=y (were =m, capped the panel at =m)
- DRM_PANEL_GOOGLE_STALLION=y verified resolved (early display)

Stallion fragment (carried from tegu bring-up config where the hardware
block is shared; verified each symbol exists in the tree):
  PHY_SNPS_EUSB2, EXYNOS_MBOX, EXYNOS_ACPM_PROTOCOL, MFD_SEC_ACPM,
  REGULATOR_S2MPS11 (board supply chain), TOUCHSCREEN_FOCALTECH_FT3683U,
  CHARGER_HL7132, MFD_MAX77779_PMIC(+IRQ+SGPIO), CHARGER_MAX77779,
  BATTERY_MAX77779, DRM_PANEL_GOOGLE_STALLION.

Deliberately NOT carried from tegu: TG4C panel, synaptics TCM touch
(different parts on stallion), modem-cpif overlay binding (stallion's
s5400 modem is unsupported in the base tree - verified by grep).

Known status: full build in progress; vmlinux link unproven. This config
is published as an in-progress milestone, not a validated boot config.

## stallion-nura-minimal.config (2026-11-29)

Resolved minimal diagnostic config: display (gs-decon + dsim + stallion panel
built-in, not modules), touch (focaltech ft3683u over SPI), USB-C
(dwc3-exynos + eusb2 phy + tusb2e11 repeater + tcpci-maxim + configfs
gadget RNDIS/ECM/ACM built-in), UFS storage, max77779/s2mpg power chain,
watchdog, pstore. 804 driver symbols disabled vs stallion-nura.config
(wifi/bt/nfc/gnss/modem/media/audio/sensors/mmc/pci/hid and non-zuma
vendor drivers). CONFIG_MODULES=n: the diagnostic kernel cannot load old
rootfs modules; initramfs modprobe failure paths verified tolerant.
Image: boot-min.img sha256 8b351e4f2ace9d917df946695b0d2dee6eda1d0cf92d2772519d81fc1ac6d461
