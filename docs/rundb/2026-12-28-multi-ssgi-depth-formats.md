---
id: 2026-12-28-multi-ssgi-depth-formats
title: What the format of the depth costs the SSGI, on an Apple, an NVIDIA and an Intel GPU, and what 16 bits lose
date: 2026-12-28
kind: ab
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3"
    driver: "'Apple M6', MoltenVK 1.4.2"
  - hardware: "Intel Core i9-14900K, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2"
    driver: "'NVIDIA GeForce RTX 3070 Ti', driver 'NVIDIA' (620.70.10), Vulkan 1.4.357"
  - hardware: "Intel Core i9-14900K, 128 GB, Intel UHD Graphics 770"
    os: "Debian 13, Linux 7.2"
    driver: "'Intel(R) Graphics (RPL-S)', driver 'Intel open-source Mesa driver' (Mesa 25.0.7-2+deb13u1), Vulkan 1.4.305"
build: Release
heads:
  projet-alpha: main@5b3ad03a
  emeraude-engine: develop@0979e034 with a test patch (never published), then with the 16-bit copy; "conventional" = develop@ac66b091 with projet-alpha main@93640271
  emeraude-base: develop@cde7bc5
idle: yes for the timings; the counts and the pictures were taken beside other work
supersedes: []
tags: [performance, depth, ssgi, macos, precision]
---

# What the format of the depth costs the SSGI

## Goal

[The reversed depth on the M6](2026-12-28-apple-m6-reversed-depth.md) made the SSGI 23 to 32 % slower with an unchanged shader. Prove the cause, choose a lighter depth, and count what it loses.

## Setup

1280 x 720, `--window-less`, screen-space lane, no frame limit, no vsync, quality factor forced to 1, no layer during the timings, launches alternated, medians of 3 launches. Times are GPU times in ms.

The test patch gave the SSGI another texture, written by one full-screen pass whose cost is in its zone:

- 0: the depth itself; 1: a copy in `R32_SFLOAT`, same values; 2: a copy in `R32_SFLOAT` of `1 - depth` (the conventional values); 3: a copy in `R16_SFLOAT`, same values.

## Results

`SSGIEffect/internal`:

| | Conventional depth, before | 0 | 1 | 2 | 3 |
|---|---:|---:|---:|---:|---:|
| Apple M6, `sponza` | 7.218 | 8.880 | 9.167 | 7.620 | 5.734 |
| Apple M6, `terrain` | 6.616 | 8.699 | 8.906 | 6.929 | 5.635 |
| RTX 3070 Ti, `sponza` | - | 1.928 | 1.927 | 1.929 | 1.858 |
| Intel UHD 770, `sponza` | 25.99 | 26.21 | 27.10 | 26.96 | 25.53 |

Images per second on the M6: `sponza` 40.2 / 37.0 / 37.0 / 39.2 / 42.3, `terrain` 37.7 / 33.7 / 33.7 / 35.9 / 37.7.

What 16 bits lose. The horizon search ran twice in one frame, with the same noise: in 32 bits, then with every sample rounded to the 16-bit value (the centre of the pixel in 32 bits both times; the last line read the real texture). Per cent of the pixels which hold a
surface, whose sky visibility moved by more than 0.01 / 0.03 / 0.1, and whose bent normal turned by more than 3 degrees (Intel UHD 770, no temporal anti-aliasing):

| | `sponza` | far hills of `terrain`, the camera 460 m up |
|---|---|---|
| Another noise in 32 bits, for scale | 90.6 / 78.5 / 48.2, 94.2 | 31.4 / 25.5 / 12.7, 29.1 |
| Half float | 0.94 / 0.26 / 0.08, 0.46 | 12.55 / 6.60 / 3.03, 6.36 |
| Half float of `depth * 2^15` | 0.97 / 0.26 / 0.08, 0.47 | 9.80 / 3.61 / 1.21, 3.51 |
| 16-bit logarithm, 24 octaves (`R16_UNORM`) | 0.05 / 0.00 / 0.00, 0.00 | 1.10 / 0.02 / 0.00, 0.03 |
| Integer code, 24 octaves (`R16_UINT`), the real texture | 0.04 / 0.00 / 0.00, 0.00 | 1.33 / 0.03 / 0.00, 0.04 |

The half float opened the sky more often than it closed it on the hills (9.1 % against 3.4 %): a bias, not a noise.

Both codes in the engine, against 0979e034, six pictures a launch, exposure pinned, no temporal anti-aliasing, levels out of 255 (Intel UHD 770, layer loaded, 0 `VUID-`). Each column of a code gives its difference
with the two launches of before:

| | | Two launches of before | 16-bit logarithm | Integer code |
|---|---|---:|---:|---:|
| `sponza` | Mean of the absolute difference | 0.210 | 0.111, 0.153 | 0.258, 0.072 |
| | p99.9 | 5.7 | 3.0, 4.2 | 7.3, 3.0 |
| | Pixels over 8 levels | 0.037 % | 0.004 %, 0.018 % | 0.078 %, 0.007 % |
| hills of `terrain` | Mean of the absolute difference | 0.241 | 0.138, 0.223 | 0.236, 0.061 |
| | p99.9 | 5.8 | 3.8, 5.3 | 5.7, 2.5 |
| | Pixels over 8 levels | 0.028 % | 0.009 %, 0.021 % | 0.024 %, 0.003 % |

The integer code on the RTX 3070 Ti: `sponza` and the hills looked at, layer loaded, synchronization validation asked for, 0 `VUID-`.

An orthographic view reads the depth buffer as before (`sponza`, view distance 20 m, RTX 3070 Ti, layer loaded, 0 `VUID-`): mean of the absolute difference 0.018 and 0.086 with the two launches of before, which
differ by 0.088 between them. The oblique projection was not drawn.

The cost in the engine, `sponza`, `SSGIEffect/internal` (medians of the launches, minimum to maximum) and the whole frame. "Before" is 0979e034:

| | Before | 16-bit logarithm | Integer code |
|---|---:|---:|---:|
| RTX 3070 Ti, SSGI | 1.905 (1.901 to 1.915) | 2.029 (2.020 to 2.043), beside a before of 1.923 | 1.917 (1.904 to 1.925) |
| RTX 3070 Ti, frame | 6.47 | 6.57, beside a before of 6.53 | 6.48 |
| Intel UHD 770, SSGI | 26.12 (26.06 to 26.15) | - | 26.52 (26.50 to 26.54) |
| Intel UHD 770, frame | 98.5 | - | 99.2 |

The integer code on the Apple M6, three alternated launches a side, median [minimum - maximum], GPU ms. "Conventional" is ac66b091, "before" 0979e034:

| | | Conventional depth | Before | Integer code |
|---|---|---:|---:|---:|
| `sponza` | `SSGIEffect/internal` | 7.235 [7.220 - 7.240] | 8.869 [8.864 - 8.915] | 6.023 [6.017 - 6.030] |
| | `SSAOEffect/trace` | 0.431 | 0.669 | 0.667 |
| | `SSREffect/trace` | 1.710 | 1.849 | 1.844 |
| | `Frame` | 19.795 [19.795 - 19.815] | 21.963 [21.912 - 21.998] | 18.869 [18.831 - 18.873] |
| | Images per second | 40.0 | 37.0 | 41.7 |
| `terrain` | `SSGIEffect/internal` | 6.579 [6.574 - 6.587] | 8.708 [8.659 - 8.717] | 5.924 [5.922 - 5.926] |
| | `SSAOEffect/trace` | 0.225 | 0.319 | 0.319 |
| | `SSREffect/trace` | 1.272 | 1.433 | 1.435 |
| | `Frame` | 17.664 [17.644 - 17.697] | 20.545 [20.508 - 20.547] | 17.622 [17.611 - 17.630] |
| | Images per second | 37.6 | 33.7 | 37.0 |

Release with AppleClang 21.0.0: 0 error, 0 warning. Both scenes looked at, layer loaded, 0 `VUID-`; mean difference with before inside the one of two launches of a program. The logarithm was drawn there too (0 `VUID-`), not timed.

## Observations

- **The values make the Apple GPU slower, not the format**: the same 32 bits cost 9.17 ms reversed and 7.62 ms conventional. It agrees with a lossless compression of the textures, which the reversed values defeat; the driver
  does not say so.
- An NVIDIA GPU does not see the values. An Intel one barely does.
- On the M6 the integer code is 0.29 ms slower than the half float of the test (the format, the decoding and the centre read in 32 bits, not told apart), and 2.8 ms faster than the depth itself.
- The Intel GPU loses 0.4 ms (1.5 % of the SSGI, 0.7 % of its frame): there the copy costs more than the lighter fetches save.
- `R16_UNORM` was drawn in and sampled without a complaint on the three GPUs; Vulkan promises `R16_UINT`, not it.

## References

- [Graphics doc 60](../subsystems/graphics/60-the-reversed-depth-of-the-views.md) § The 16-bit copy the SSGI reads; earlier run: [the reversed depth on the M6](2026-12-28-apple-m6-reversed-depth.md).
