# Isolde V1 up/down candidate r02 — NOT ACTIVE

Scope: only the two walking directions from `Attachments/Isolde/IsoldeUPandDown.mp4`. Existing V1 idle and all other characters/versions remain untouched. Original walk versions were saved with `clip_versions.py` as UpBefore20261202 and DownBefore20261202.

The complete source was scanned: frames 0–119 show the back/up walk; 120–239 show the front/down walk. Both movements are present. No new generation is required merely because the endpoint poses do not match.

Native candidate contains both complete halves (120 frames each), with the existing pipeline's flatLight correction, one anchor and original figureUnits 2.66. No interpolation, crossfade or synthetic frames were introduced.

| Candidate | Frames | Seam / p90 | Light / p90 | Position jump / normal max | Result |
| --- | ---: | ---: | ---: | ---: | --- |
| Up 0–119 | 120 | 3.369 | 0.064 | 31.59 / 6.18 px | Fails seam and position |
| Down 120–239 | 120 | 1.634 | 0.699 | 5.12 / 6.37 px | Fails seam |

An exhaustive search of final native frames found the longest intervals passing both the direct frame seam and the five-frame seam:

| Direction | Source inclusive frames | Frame count | Direct seam / p90 | Five-frame seam / p90 |
| --- | --- | ---: | ---: | ---: |
| Up | 52–88 | 37 | 0.940 | 0.969 |
| Down | 175–215 | 41 | 0.962 | 0.892 |

These are shorter than the active 40/83-frame clips. They were NOT activated, cut into final delivery qualities or substituted automatically. The full candidate is preserved for review. No roster, overrides, package, game code or executable changed. No cook was started.

Evidence in `build/`: `isolde-updown-candidate-check.json`, `isolde-updown-candidate-seams.png`, `isolde-drawn-move-up-loop-candidates.json`, `isolde-drawn-move-down-loop-candidates.json`, `isolde-v1-updown-half-analysis.json`, `isolde-v1-updown-tracked-analysis.json`, `isolde-updown-border-check.json`.

Delivery chain: native candidate generated; cinema generated automatically by the native tool (running when this review was written); 64/36 NOT generated; active data NOT changed; roster NOT applied; cook NOT done; runtime NOT verified; commit NOT done because candidate fails quality gate.
