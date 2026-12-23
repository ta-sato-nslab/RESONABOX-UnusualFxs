# UnusualFxs

![UnusualFxs Hero](images/hero.png)

**Rarely-used special effects for the edge of your pedalboard — packed into a single RESONA BOX.**

UnusualFxs brings together 7 expressive, specialty effects (**Feedbacker**, **Pitch Bend**, **Frequency Shifter**, **Glitch Repeater / Freeze**, **Slicer**, **Retrorizer / Tape Warble**, and **Tape Stop**) plus a muted **Strobe Tuner** in one fast, zero-reboot Box App. It is designed primarily for simple standalone use at the edge of your pedalboard or FX loop, while also supporting simultaneous multi-effect chains via **MultiFxMode** and full **MIDI** control.

---

**めったに使わない特殊効果のエフェクトを、ボードの端に置いた RESONA BOX で実現。**

UnusualFxs は、7系統の個性的な特殊エフェクト（**Feedbacker / Pitch Bend / Freq Shifter / Glitch Repeater / Slicer / Retrorizer / Tape Stop**）とミュート付き **Strobe Tuner** を1つの Box App に凝縮しました。基本は単体エフェクトとしてのシンプルな運用を想定しつつ、**MultiFxMode**（マルチストンプ風チェーン一覧）や **MIDI 連携** による複数同時利用も視野に入れた設計です。アプリ起動時に付属 DSP（`UnusualFxs DSP`）を演奏チェーンへ自動ロードし、保存済みプリセット枠への書き込みは行いません。

---

## Screen Previews / 画面プレビュー

| Chain View (`MultiFxMode`) | Pitch Bend |
|---|---|
| ![Chain View](images/chain.png) | ![Pitch Bend](images/pitch.png) |

| Glitch Repeater | Slicer |
|---|---|
| ![Glitch Repeater](images/glitch.png) | ![Slicer](images/slicer.png) |

| Retrorizer | Global Menu |
|---|---|
| ![Retrorizer](images/retrorizer.png) | ![Global Menu](images/menu.png) |

| MIDI Settings |
|---|
| ![MIDI Settings](images/midi.png) |

---

## Signal Chain & Accent Colors / シグナルチェーンとテーマカラー

All 7 effects can be toggled independently. When multiple effects are active simultaneously, audio flows in fixed series order from **Input (Right) -> Output (Left)**:

7つのエフェクトはすべて独立して ON/OFF でき、複数同時に有効な場合は以下の順序（入力側→出力側）で直列処理されます。

| # | Effect | Accent Color | RGB | Default MIDI ON/OFF CC |
|---:|---|---|---|---:|
| 1 | **Feedbacker** | Amber | `(255, 146, 43)` | CC 82 |
| 2 | **Pitch Bend** | Red | `(235, 65, 64)` | CC 80 |
| 3 | **Freq Shifter** | Cyan | `(34, 211, 238)` | CC 83 |
| 4 | **Glitch Repeater** | Green | `(46, 204, 113)` | CC 84 |
| 5 | **Slicer** | Blue | `(55, 145, 242)` | CC 81 |
| 6 | **Retrorizer** | Yellow | `(234, 179, 8)` | CC 85 |
| 7 | **Tape Stop** | Purple | `(168, 85, 247)` | CC 86 |
| — | **Strobe Tuner** | White | `(244, 246, 240)` | — |

---

## Controls / 操作

| Action / 操作 | Effect Screen (Standalone) | Chain Screen (`MultiFxMode`) | Global Menu / MIDI Settings |
|---|---|---|---|
| **Enc1 Turn** | Select parameter (vertical scroll) / パラメータ選択 | Move focus Left/Right (`OUT <- IN`) / フォーカス左右移動 | Select item / 項目選択 |
| **Enc1 Click** | Return to Chain (`MultiFxMode` ON) / チェーン画面へ戻る | Open focused effect / 編集画面を開く | Open item / Toggle `MultiFxMode` |
| **Enc1 Double** | Open Global Menu / メニューを開く | Open Global Menu / メニューを開く | Back / 前の画面へ戻る |
| **Enc1 Long** | Toggle Key Lock / キーロック切替 | Toggle Key Lock / キーロック切替 | Toggle Key Lock / キーロック切替 |
| **Enc2 Turn** | Edit value (1/3/8x speed accel) / 値変更（速度加速対応） | — | Edit MIDI CC / Toggle `MultiFxMode` |
| **Enc2 Click** | Toggle current effect ON/OFF / ON/OFF切替 | Toggle focused effect ON/OFF / フォーカス中をON/OFF | Back / 前の画面へ戻る |
| **Footswitch** | Toggle current effect ON/OFF / ON/OFF切替 | Toggle focused effect ON/OFF / フォーカス中をON/OFF | — |

### MultiFxMode (Multi-Stomp Chain View / マルチストンプ風チェーン画面)
- Enable **MultiFxMode** in Global Menu (default `OFF`, persisted across reboots) to switch to a 7-column pedalboard overview (`OUT <- IN`, right-to-left).
- Active pedals fill with their signature accent color; **Pitch Bend** animates its red fill bottom-to-top in real time.
- Turn **Enc1** to move across pedals, press **Enc2** or the **Footswitch** to toggle ON/OFF directly, and click **Enc1** to dive into parameters (click **Enc1** again to return to Chain).
- グローバルメニューの **MultiFxMode**（初期値 `OFF`、保存対象）を `ON` にすると、ペダルボード慣習の **右（入力）→左（出力）** の7列チェーン画面が使えます。Pitch Bend はスイープ量に応じて赤ゲージが下から上へリアルタイムに伸びます。

### Key Lock, LED & Strobe Tuner / キーロック・LED・チューナー
- Switching screens preserves every effect's ON/OFF state; colored bars next to the `ON/OFF` badge show other active effects in chain order.
- LED lights in the active effect's accent color (current effect if active, otherwise first active effect in the chain; off when all bypassed or in Tuner).
- Key Lock prevents accidental parameter edits while keeping ON/OFF switching and MIDI active.
- **Strobe Tuner** mutes guitar output and displays note name, ±50 cent needle meter, and strobe bar. Turn **Enc2** to adjust A4 reference (`425.0–455.0 Hz` in `0.1 Hz` steps, default `440.0 Hz`, persisted).

---

## Effects & Parameters / エフェクト別パラメータ

### 1. Feedbacker (Acoustic Feedback / アコースティック・フィードバック)
Amp-like sympathetic feedback model with 3 prime delay lines, in-loop tone shaping, soft-clip drive, and silence-gated self-limiting.

| Parameter | Range | Default |
|---|---|---|
| Feedback | 0 – 100 % | 65 % |
| Tone | 0 – 100 % | 55 % |
| Low Cut | 80 – 600 Hz | 160 Hz |
| Drive | 0 – 100 % | 45 % |
| Rise | 50 – 4,000 ms | 600 ms |
| Return | 50 – 2,000 ms | 350 ms |
| Mix | 0 – 100 % | 75 % |
| Level | -24 – +12 dB | 0 dB |

### 2. Pitch Bend
Momentary whammy-style pitch sweep with real-time red progress bar and semitone (`NOW`) readout.

| Parameter | Range | Default |
|---|---|---|
| Shift | -24 – +24 st | +12 st |
| Rise | 10 – 2,000 ms | 200 ms |
| Return | 10 – 2,000 ms | 200 ms |
| Mix | 0 – 100 % | 100 % |
| Curve | -100 – +100 % (0 = linear) | 0 % |
| Level | -24 – +12 dB | 0 dB |

### 3. Freq Shifter (Frequency Shifter / 周波数シフター)
Hilbert-transform single-sideband frequency shifter for metallic, ring-mod, and sci-fi sweeps.

| Parameter | Range | Default |
|---|---|---|
| Shift | -1,000 – +1,000 Hz | 120 Hz |
| Rise | 10 – 2,000 ms | 150 ms |
| Return | 10 – 2,000 ms | 150 ms |
| Feedback | 0 – 95 % | 20 % |
| Mix | 0 – 100 % | 100 % |
| Level | -24 – +12 dB | 0 dB |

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
| Decay | 0 – 100 % | 15 % |
| Mix | 0 – 100 % | 100 % |
| Level | -24 – +12 dB | 0 dB |

### 5. Slicer
16-step rhythmic gate with live step visualizer.

| Parameter | Range | Default |
|---|---|---|
| Pattern | 1/32, 1/16, 1/8, Syncopation, Gallop, Break | 1/16 |
| Clock | BPM / ms | BPM |
| BPM | 40 – 300 (Clock = BPM) | 120 |
| Step | 10 – 2,000 ms (Clock = ms) | 125 ms |
| Level | -24 – +12 dB | 0 dB |

### 6. Retrorizer (Radio / Lo-Fi + Tape Warble)
Band-limited radio/phone voice, asymmetric saturation, bit/sample-rate crush, dual-LFO wow & flutter tape warble, and subtle tape dropouts.

| Parameter | Range | Default |
|---|---|---|
| Band | Wide / Radio / Phone / Lo-Fi | Radio |
| Low Cut | 60 – 1,200 Hz | 300 Hz |
| High Cut | 800 – 12,000 Hz | 3,200 Hz |
| Drive | 0 – 100 % | 35 % |
| Crush | 0 – 100 % | 20 % |
| Warble | 0 – 100 % | 25 % |
| Rate | 0.2 – 8.0 Hz | 1.8 Hz |
| Dropout | 0 – 100 % | 10 % |
| Mix | 0 – 100 % | 100 % |
| Level | -24 – +12 dB | 0 dB |

### 7. Tape Stop
Turntable/tape deceleration with Stop, Bounce, and Half-Speed modes plus configurable spin-up time.

| Parameter | Range | Default |
|---|---|---|
| Mode | Stop / Bounce / Half | Stop |
| Stop Time | 50 – 2,000 ms | 450 ms |
| Start Time | 0 – 2,000 ms (0 = instant) | 200 ms |
| Curve | -100 – +100 % | 0 % |
| Mix | 0 – 100 % | 100 % |
| Level | -24 – +12 dB | 0 dB |

---

## MIDI & Tempo Sync / MIDI とテンポ同期

- Open **Global Menu -> MIDI Settings** to configure independent CCs for all 7 effects.
- **ON/OFF** CCs treat `0–63` as OFF and `64–127` as ON. MIDI works regardless of which screen is currently displayed; assigning the same CC to multiple effects controls them together.
- Each parameter can be mapped to CC `0–127` (`--` = unassigned). Reusing a CC within the same effect automatically clears its previous assignment.
- **Tempo Sync** (available on all 6 time-based effects; excludes Retrorizer) locks to incoming MIDI Clock (`0xF8`):
  - **Slicer / Glitch Repeater**: automatically follows external BPM while clock is present.
  - **Feedbacker / Pitch Bend / Freq Shifter / Tape Stop**: scales Rise/Return (and Stop/Start Time) relative to 120 BPM (e.g. `200 ms` at `100 BPM` becomes `240 ms`) and reverts when clock stops.

---

## Build, Verify & Install / ビルド・検証・導入

```powershell
./projects/unusual-fxs/verify.ps1 -Preview
```

Runs all 11 host unit test suites, `resona-lab check`, DSP `.rpk` build, Box App `.rpk` build, and screen preview generation. To install on RESONA BOX, open `projects/unusual-fxs` in **Resona Lab** and click **Install on Box** (or bundle via `resona-lab app bundle` for Creator Lab Community upload).
