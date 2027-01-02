---
id: 2027-01-02-rtx-3070-ti-taa-depth-by-degrees
title: "Temporal anti-aliasing: the depth test by degrees and the bounded colour box, before and after"
date: 2027-01-02
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "nvidia 620.70.10"
build: Release
heads:
  projet-alpha: main@7e1c5fd3
  emeraude-engine: develop@d5bd6a0a (before); the same + the change of this run (after)
  emeraude-base: develop@67cebea5
idle: false (pictures only, nothing is read from a clock)
supersedes: []
tags: [taa, ghosting, water, ocean, disocclusion]
---

# Temporal anti-aliasing: the depth test by degrees and the bounded colour box, before and after

## Goal

Find what draws a comb inside the water at a low frame rate, and dark grains on the ground a figure uncovers; prove the corrections, and that a still picture and the trails do not pay for them.

## Setup

- The downstream testbed, window-less 1280 x 720, validation layer inserted, temporal anti-aliasing on, exposure pinned at f/8, 0.008 s, ISO 100.
- Shore: `terrain`, `forest=false,clouds=false,start-phase=25,day-duration=100000`, `Core/Video/FrameRateLimit` = 12, free flight at (794.29, 204.00, 1763.57) looking at (803.54, 201.92, 1762.83). `temporalCapture(4)`
  about every 0.7 s, with `TemporalAA/DebugView` = 0, 1 and 2.
- Figure: `animation-debug`, `model=uneven-ground`, screen-space lane, (3.6, 0.2, 2.6) looking at (3.6, 0.1, 0.0), one picture about every 0.35 s for 32 s. The feet: (3.6, 1.5, 2.0) looking at (3.6, 0.0, 0.1), 24 s.
- Still: `relief`, `temporalCapture(16)` after 14 s.

## Results

Three steps: A = before; B = the colour box held between the least and the greatest of the 3x3; C = B + the depth gap graded from 1 to 3 % (trial); final = C + the guard for infinite and NaN depths.

| | A | B | C | Final |
|---|---|---|---|---|
| Shore, view 1: pixels whose decision jumps by more than 60 / 255 from both neighbouring rows | 101 574 (144 pictures) | - | 61 248 (144) | 55 930 (140) |
| The worst picture | 2 951 | - | 1 270 | 1 269 |
| Figure: lone pixels darker than the still ground by 25 (pictures) | 9 316 (84) | 5 292 (83) | 4 628 (97) | 4 657 (97) |
| The worst picture | 445 | 336 | 190 | 209 |
| Feet, ring of 4 to 30 pixels: share away by more than 6 / 12 / 25 | 15.61 / 6.12 / 1.02 % | - | 15.76 / 6.10 / 0.98 % | - |
| `relief`, still: peak to peak mean, share > 8, most | 1.130, 0.0156 %, 29 | - | - | 1.134, 0.0156 %, 27 |

Without any anti-aliasing: figure 6 846 (83 pictures), worst 231; feet 14.77 / 5.37 / 0.78 %.

Every launch: exit 0, 0 `VUID-`.

## Observations

- View 2 showed the comb in red AND in blue: the water fails the test on both sides, as it comes nearer or goes away. It is the same surface.
- B alone left the combs of the shore.
- ⚠️ Two detectors were thrown away: one which looked for alternating rows in the final picture counted the texture of the sand, then the foam. The decision itself (view 1) has neither.
- The lone dark pixels without anti-aliasing are the ground's own thin lines, broken by the sampling: the floor of that measure is not zero.
- Thin pale lines on the sand, one per position of the waterline, stay: about 140 over 212 to 216 pictures before and after. Tagging as water every pixel whose 3x3 shows some, tried for them, changed nothing (133, then 139).
- Not measured: the GPU cost, 60 frames per second, macOS, Windows, AMD.

## References

- The temporal anti-aliasing doc (graphics docs, `13-12-post-processing-effects/06`), § The depth test goes by degrees; the runs `2027-01-01-rtx-3070-ti-taa-water-identity-on-a-shore` and
  `2027-01-02-apple-m6-scenes-released-and-cascades-validation`.
