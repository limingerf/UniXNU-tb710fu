# TB710FU USB CDC-ACM Console (`COM5`)

`package/Tb710fuUsbCdc/` provides a hardware-verified USB CDC-ACM diagnostic console and interactive shell (`VID:PID 1209:0001`, serial `TB710FUCDC001`, Windows `COM5`) over the SM8650 DWC3 controller (`tb710fu-cdc=1`).

## Hardware & Transport Facts

- **Controller**: DWC3 core `0x00a600000` (`dr_mode = "otg"`), SMMU stream ID `0x40`, eUSB2 PHY `0x088e3000`.
- **Protocol & Buffering**:
  - `CdcKernelTap` (`patches/xnu/core/` tap on `_cnputc` / `PE_kputc`) captures early kernel console text into a static 64 KiB lock-free ring buffer without duplicating `serial_putc_options`.
  - `CdcTransportGuard` fails closed unless device role, clocks/PHY, identity SMMU route, and aligned contiguous DMA are verified.
  - `GopDisplay` startup is sequenced after CDC streaming is armed so early boot output is never masked.
- **USB 3.0 OTG Coexistence**: `Tb710fuOtg` (`kern.tb710fu_otg_usb3=8` default, `tb710fu-otg-usb3=0` USB2 fallback) switches the Type-C port cleanly between 5 Gbps Host mode and `COM5` CDC device mode when an external device is attached/detached.

## Interactive Diagnostic Commands (`COM5`, 115200 8N1)

Common built-in commands: `help`, `disp`, `gpu`, `cpu`, `power`, `bl`, `input`, `wifi`, `bt`, `iris`, `cam`, `audio`, `frame`, `type <text>`, `ps`, `ioreg`, `ls`, `cat`, `stat`, `edl`, `reboot`.

## Host Verification & Limits

```sh
python3 scripts/check_usb_cdc_protocol.py
```

Compiles the CDC-ACM protocol, ring buffer, and `CdcTransportGuard` test suite with `-Wall -Wextra -Werror` and ASan/UBSan. Because the USB drain runs on a scheduled kernel worker, final panic lines after the scheduler halts may not flush over USB.
