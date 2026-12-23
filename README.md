# UnusualFxs

![UnusualFxs Hero](images/hero.png)

**Rarely-used special effects for the edge of your pedalboard — packed into a single RESONA BOX.**

UnusualFxs brings together 7 expressive specialty effects (**Feedbacker**, **Pitch Bend**, **Frequency Shifter**, **Glitch Repeater / Freeze**, **Slicer**, **Retrorizer / Tape Warble**, and **Tape Stop**) plus a muted **Chromatic Tuner** in one fast, zero-reboot Box App. It is designed primarily for simple standalone single-effect use at the edge of your pedalboard or FX loop, with full **MIDI** control available when you want to integrate it into a larger rig.

---

**めったに使わない特殊効果のエフェクトを、ボードの端に置いた RESONA BOX で実現。**

UnusualFxs は、7系統の個性的な特殊エフェクト（**Feedbacker / Pitch Bend / Freq Shifter / Glitch Repeater / Slicer / Retrorizer / Tape Stop**）とミュート付き **クロマチックチューナー** を1つの Box App に凝縮しました。基本は単体エフェクトとしてのシンプルな運用を想定しつつ、必要に応じて **MIDI 連携** にも対応した設計です。アプリ起動時に付属 DSP（`UnusualFxs DSP`）を演奏チェーンへ自動ロードし、保存済みプリセット枠への書き込みは行いません。

---

## Screen Previews / 画面プレビュー

| Pitch Bend | Glitch Repeater |
|---|---|
| ![Pitch Bend](images/pitch.png) | ![Glitch Repeater](images/glitch.png) |

| Slicer | Retrorizer |
|---|---|
| ![Slicer](images/slicer.png) | ![Retrorizer](images/retrorizer.png) |

| Global Menu |
|---|
| ![Global Menu](images/menu.png) |

---

## Effects & Accent Colors / エフェクト一覧とテーマカラー

All 7 effects can be switched instantly without rebooting and toggled independently. When multiple effects are active, audio flows in fixed series order:

7つのエフェクトは再起動なしで瞬時に切り替えでき、それぞれ独立して ON/OFF できます。複数同時に有効な場合は以下の順序（入力側→出力側）で直列処理されます。

| # | Effect | Accent Color | RGB | Default MIDI ON/OFF CC |
|---:|---|---|---|---:|
| 1 | **Feedbacker** | Amber | `(255, 146, 43)` | CC 82 |
| 2 | **Pitch Bend** | Red | `(235, 65, 64)` | CC 80 |
| 3 | **Freq Shifter** | Cyan | `(34, 211, 238)` | CC 83 |
| 4 | **Glitch Repeater** | Green | `(46, 204, 113)` | CC 84 |
| 5 | **Slicer** | Blue | `(55, 145, 242)` | CC 81 |
| 6 | **Retrorizer** | Yellow | `(234, 179, 8)` | CC 85 |
| 7 | **Tape Stop** | Purple | `(168, 85, 247)` | CC 86 |
| — | **Chromatic Tuner** | White | `(244, 246, 240)` | — |

---

## Controls / 基本操作

| Action / 操作 | Effect Screen / エフェクト画面 | Global Menu / MIDI Settings |
|---|---|---|
| **Enc1 Turn** | Select parameter (vertical scroll) / パラメータ選択 | Select item / 項目選択 |
| **Enc1 Click** | — | Open item / 項目を開く |
| **Enc1 Double** | Open Global Menu / グローバルメニューを開く | Back / 前の画面へ戻る |
| **Enc1 Long** | Toggle Key Lock / キーロック切替 | Toggle Key Lock / キーロック切替 |
| **Enc2 Turn** | Edit value (1/3/8x speed accel) / 値変更（速度加速対応） | Edit MIDI CC / 設定変更 |
| **Enc2 Click** | Toggle current effect ON/OFF / ON/OFF切替 | Back / 前の画面へ戻る |
| **Footswitch** | Toggle current effect ON/OFF / ON/OFF切替 | — |

### Key Lock, LED, Auto-Save & Chromatic Tuner / キーロック・LED・自動保存・チューナー
- Switching screens preserves every effect's ON/OFF state; small colored bars next to the `ON/OFF` badge show any other active effects in chain order.
- LED lights in the active effect's accent color (current effect if active, otherwise first active effect in the chain; off when all bypassed or in Tuner).
- Key Lock prevents accidental parameter edits while keeping ON/OFF switching and MIDI active.
- **Auto-Save & Reset Defaults**: All effect parameters, last selected effect, MIDI settings, A4 reference, and `MultiFxMode` are automatically saved shortly after editing; for live safety, all effects always start **OFF** on boot. Use **Global Menu -> Reset Defaults** (with confirmation) to restore factory defaults at any time (各エフェクトのパラメータ、最後に選択したエフェクト、MIDI設定、A4基準周波数、MultiFxModeは編集後に自動保存されます。ライブでの安全のため、起動時はすべてのエフェクトがOFFから始まります。グローバルメニューの **Reset Defaults** から確認画面付きでいつでも初期化できます).
- **Chromatic Tuner** mutes guitar output and displays note name, ±50 cent needle meter, and a pitch-deviation strobe-style indicator bar (クロマチックチューナーは出力をミュートし、音名・±50セント針式メーター・音程偏差に応じたストロボ風インジケーターを表示します). Turn **Enc2** to adjust A4 reference (`425.0–455.0 Hz` in `0.1 Hz` steps, default `440.0 Hz`, persisted).

---

## Parameters / エフェクト別パラメータ

### 1. Feedbacker (Acoustic Feedback / アコースティック・フィードバック)
Amp-like sympathetic feedback model with 3 prime delay lines, in-loop tone shaping, soft-clip drive, and silence-gated self-limiting.

| Parameter | Range | Default |
|---|---|---|
| Feedback | 0 – 100 % | 80 % |
| Tone | 0 – 100 % | 55 % |
| Low Cut | 80 – 600 Hz | 160 Hz |
| Drive | 0 – 100 % | 50 % |
| Rise | 0.1 – 10.0 s | 3.0 s |
| Return | 50 – 2,000 ms | 50 ms |
| Mix | 0 – 100 % | 100 % |
| Level | -24.0 – +12.0 dB (0.1 dB step) | 0.0 dB |

### 2. Pitch Bend
Momentary whammy-style pitch sweep with real-time red progress bar and semitone (`NOW`) readout.

| Parameter | Range | Default |
|---|---|---|
| Shift | -24 – +24 st | +12 st |
| Rise | 10 – 2,000 ms | 200 ms |
| Return | 10 – 2,000 ms | 200 ms |
| Mix | 0 – 100 % | 100 % |
| Curve | -100 – +100 % (0 = linear) | 0 % |
| Level | -24.0 – +12.0 dB (0.1 dB step) | 0.0 dB |

### 3. Freq Shifter (Frequency Shifter / 周波数シフター)
Hilbert-transform single-sideband frequency shifter for metallic, ring-mod, and sci-fi sweeps.

| Parameter | Range | Default |
|---|---|---|
| Shift | -1,000 – +1,000 Hz | 120 Hz |
| Rise | 10 – 2,000 ms | 150 ms |
| Return | 10 – 2,000 ms | 150 ms |
| Feedback | 0 – 95 % | 20 % |
| Mix | 0 – 100 % | 100 % |
| Level | -24.0 – +12.0 dB (0.1 dB step) | 0.0 dB |

### 4. Glitch Repeater (Stutter / Reverse / Freeze / Scatter)
Momentary micro-looper and chord freezer with speed pitch-shift, jitter, and feedback decay.

| Parameter | Range | Default |
|---|---|---|
| Mode | Repeat / Reverse / Freeze / Scatter | Repeat |
| Clock | BPM / ms | BPM |
| BPM | 40 – 300 (Clock = BPM) | 120 |
| Div | 1/4, 1/8, 1/16, 1/32, 1/64 (Clock = BPM) | 1/16 |
| Length | 10 – 500 ms (Clock = ms) | 125 ms |
| Speed | -12 – +12 st | 0 st |
| Jitter | 0 – 100 % | 0 % |
| Decay | 0 – 100 % | 100 % |
| Dry | 0 – 100 % | 0 % |
| Wet | 0 – 100 % | 100 % |
| Level | -24.0 – +12.0 dB (0.1 dB step) | 0.0 dB |

### 5. Slicer
16-step rhythmic gate with live step visualizer.

| Parameter | Range | Default |
|---|---|---|
| Pattern | 1/32, 1/16, 1/8, Syncopation, Gallop, Break | 1/16 |
| Clock | BPM / ms | BPM |
| BPM | 40 – 300 (Clock = BPM) | 120 |
| Time | 10 – 2,000 ms (Clock = ms, 1/4-note duration) | 500 ms |
| Level | -24.0 – +12.0 dB (0.1 dB step) | 0.0 dB |

### 6. Retrorizer (Radio / Lo-Fi + Tape Warble)
Band-limited radio/phone voice, asymmetric saturation, bit/sample-rate crush, optional dual-LFO wow & flutter tape warble, subtle tape dropouts, and smooth `Off Time` fade-out to dry with real-time yellow fill animation.

| Parameter | Range | Default |
|---|---|---|
| Band | Wide / Radio / Phone / Lo-Fi | Radio |
| Low Cut | 60 – 1,200 Hz | 300 Hz |
| High Cut | 800 – 12,000 Hz | 3,200 Hz |
| Drive | 0 – 100 % | 25 % |
| Crush | 0 – 100 % | 0 % |
| Warble | 0 – 100 % | 0 % |
| Rate | 0.2 – 8.0 Hz | 1.5 Hz |
| Dropout | 0 – 100 % | 0 % |
| Mix | 0 – 100 % | 100 % |
| Off Time | OFF (0) / 0.1 – 20.0 s | OFF |
| Level | -24.0 – +12.0 dB (0.1 dB step) | 0.0 dB |

### 7. Tape Stop
Turntable/tape deceleration with **Stop** (instant recovery), **Stop/Start** (spin-up recovery on OFF at any timing), **Bounce**, and **Half-Speed** modes, with real-time purple fill animation.

| Parameter | Range | Default |
|---|---|---|
| Mode | Stop / Stop/Start / Bounce / Half | Stop |
| Stop Time | 50 – 2,000 ms | 450 ms |
| Start Time | 0 – 2,000 ms (0 = instant / Stop Time fallback in Stop/Start) | 200 ms |
| Curve | -100 – +100 % | 0 % |
| Mix | 0 – 100 % | 100 % |
| Level | -24.0 – +12.0 dB (0.1 dB step) | 0.0 dB |

---

## MIDI & Multi-Effect Use / MIDI と複数同時利用

While UnusualFxs is built around simple single-effect operation, all 7 effects run in the DSP chain and can also be combined when needed via MIDI or the optional `MultiFxMode`.

### MIDI Control & Tempo Sync / MIDI 制御とテンポ同期

![MIDI Settings](images/midi.png)

- Open **Global Menu -> MIDI Settings** to configure independent CCs for all 7 effects.
- **ON/OFF** CCs treat `0–63` as OFF and `64–127` as ON. MIDI works regardless of which screen is currently displayed; assigning the same CC to multiple effects controls them together.
- Each parameter can be mapped to CC `0–127` (`--` = unassigned). Reusing a CC within the same effect automatically clears its previous assignment.
- **Tempo Sync** (available on all 6 time-based effects; excludes Retrorizer) locks to incoming MIDI Clock (`0xF8`):
  - **Slicer / Glitch Repeater**: automatically follows external BPM while clock is present.
  - **Feedbacker / Pitch Bend / Freq Shifter / Tape Stop**: scales Rise/Return (and Stop/Start Time) relative to 120 BPM (e.g. `200 ms` at `100 BPM` becomes `240 ms`) and reverts when clock stops.

### Optional: MultiFxMode (OFF by default / 任意機能・初期値 OFF)

![Chain View](images/chain.png)

- For multi-effect pedalboard workflows, you can enable **MultiFxMode** in Global Menu (default `OFF`, persisted across reboots).
- When enabled, a 7-column pedalboard chain view (`OUT <- IN`, right-to-left) lets you browse pedals with **Enc1 Turn**, toggle ON/OFF directly with **Enc2 Click** or the **Footswitch**, and click **Enc1** to jump into a pedal's parameter screen (click **Enc1** again to return to the chain view). Pitch Bend animates its red fill bottom-to-top in real time.
- 複数エフェクトを画面上で俯瞰したい場合は、グローバルメニューの **MultiFxMode**（初期値 `OFF`）を `ON` にすることで、右（入力）→左（出力）の7列チェーン画面を利用できます。Enc1 回転で移動、Enc2 短押し／フットスイッチで直接 ON/OFF、Enc1 短押しで編集画面との行き来が可能です。

---

## Build, Verify & Install / ビルド・検証・導入

```powershell
./projects/unusual-fxs/verify.ps1 -Preview
```

Runs all 11 host unit test suites, `resona-lab check`, DSP `.rpk` build, Box App `.rpk` build, and screen preview generation. To install on RESONA BOX, open `projects/unusual-fxs` in **Resona Lab** and click **Install on Box** (or bundle via `resona-lab app bundle` for Creator Lab Community upload).

---

## License / ライセンス

- Copyright © 2026 n-s-lab.tokyo
- Licensed under the **GNU General Public License v3.0 (GPL-3.0)** — see [LICENSE](LICENSE) and the source repository at [https://github.com/ta-sato-nslab/RESONABOX-UnusualFxs](https://github.com/ta-sato-nslab/RESONABOX-UnusualFxs).
- Built with the **Resona SDK** (Copyright © 2026 Livtra Technology Co., Ltd., licensed under GNU GPL-3.0).

---

- Copyright © 2026 n-s-lab.tokyo
- 本プロジェクトは **GNU General Public License v3.0 (GPL-3.0)** の下でライセンスされています（詳細は [LICENSE](LICENSE) およびソースリポジトリ [https://github.com/ta-sato-nslab/RESONABOX-UnusualFxs](https://github.com/ta-sato-nslab/RESONABOX-UnusualFxs) を参照）。
- **Resona SDK**（Copyright © 2026 Livtra Technology Co., Ltd.、GNU GPL-3.0 ライセンス）を使用して構築されています。
