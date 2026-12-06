# Notices and attribution

Flux bundles or derives from the following third-party material.

## u8g2 subset

`main/vendor/u8g2/` contains a subset of the u8g2 graphics library:

- `u8g2.h`, `u8x8.h`
- `u8g2_setup.c`, `u8g2_buffer.c`, `u8g2_font.c`, `u8g2_hvline.c`,
  `u8g2_ll_hvline.c`, `u8g2_box.c`, `u8g2_line.c`, `u8g2_circle.c`,
  `u8g2_bitmap.c`, `u8g2_intersection.c`, `u8g2_polygon.c`, `u8g2_kerning.c`
- `u8x8_setup.c`, `u8x8_8x8.c`, `u8x8_display.c`, `u8x8_cad.c`,
  `u8x8_byte.c`, `u8x8_gpio.c`, `u8x8_capture.c`, `u8x8_u16toa.c`,
  `u8x8_u8toa.c`

Copyright (c) 2016, olikraus@gmail.com. All rights reserved. Distributed under
the BSD 2-Clause license reproduced in
[main/vendor/u8g2/LICENSE](main/vendor/u8g2/LICENSE).

## Fonts

`main/fonts/` contains U8g2 bitmap arrays generated from the SolarOS default TTF
faces with `fonts/generate_u8g2_fonts.py` from the SolarOS repository. SolarOS is
Copyright 2026 nilseuropa and is licensed under the Apache License 2.0.

The generated arrays are used unmodified. To regenerate them, use the SolarOS
font tooling with sizes 12, 16, 20, 24, 28, and 40 and the default ASCII plus
Latin-1 ranges.

## SolarOS public ABI headers

`include/` contains copies of generated SolarOS native ABI headers
(`solar_os_native_abi.h`, `solar_os_native_app_abi.h`,
`solar_os_native_service_abi.h`, `solar_os_key_codes.h`). They are part of
SolarOS, Copyright 2026 nilseuropa, Apache License 2.0.

## SolarOS loader validator (tests only)

`make loader-check` compiles `../src/services/solar_os_native_elf.c` from a
SolarOS checkout to validate the built module. That file is not part of the Flux
repository or the distributed module.

## Application code

The Flux application code is MIT-licensed; see [LICENSE](LICENSE).
