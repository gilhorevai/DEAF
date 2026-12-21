# DEAF and felucca-bsp

`firmware/bsp` is the felucca-bsp submodule (MPL-2.0) as Felucca 1.8.5 pins it. DEAF never commits inside it.
DEAF's changes to BSP files are patches in `firmware/bsp-patches/*.patch` (unified diffs, paths `a/chip/...`), applied by
`tools/bsp_patch.py` to a copy in `build/bsp/` (exact-match hunks: a patch that no longer applies stops the build).
`tools/build.py` and `tests/run_tests.sh` run it first and put `build/bsp/chip` ahead of `firmware/bsp/chip` on the
include path; `felucca.c` and `tests/ota_test.c` include `"ota.c"` through that path.

| Patch | File | What | From |
|---|---|---|---|
| 0001-ota-sampler-bank-and-staged-loader | chip/ota.c | an update that would overwrite the sample bank's flash (a smaller layout) refuses (-17) unless the bank is packed away; `OTA_STAGED_RC` / `ota_staged` and a cleanup that keeps a staged loader for the boot stub | PIGEON (The Shrimp Blimp; the staged loader after the ChoralRoot FM-1 contributors) |

Not patched, done in `firmware/src` with 1.8.5's own hooks instead:

- `fm1_flash.h`: PIGEON patched the plain window and the writable regions. 1.8.5's `fm1_flash_policy.h` takes
  `FL_APP_END` and `FM1_FLASH_WRITE_REGIONS`; `felucca.c` defines both from `ko_layout.h` when `FELUCCA_KO_STORAGE`.
- `libc.c`: PIGEON's `memmove` is not needed (nothing in DEAF calls it).
- `usb.c`, `fm1_usb.h`: PIGEON's EP4 OUT USB-sampling stream and its flash-wait poll are **not ported**
  (`FELUCCA_USB_SAMPLE 0`); 1.8.5 has its own USB audio output (`FELUCCA_UAC_OUT`) to build it on later.
  PIGEON's `SXQ 128` (screen-reader messages) is set from `felucca.c` before including `usb.c`, which 1.8.5 allows.

`firmware/loader/loader.c` still includes the unpatched `../bsp/chip/ota.c`: the loader does not need the patch.
