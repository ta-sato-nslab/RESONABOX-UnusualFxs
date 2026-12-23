# UnusualFxs

![UnusualFxs Hero](images/hero.png)

[English](#english) | [日本語](#日本語)

---

## English

**Rarely-used special effects for the edge of your pedalboard — packed into a single RESONA BOX.**

UnusualFxs brings together 7 expressive specialty effects (**Feedbacker**, **Pitch Bend**, **Frequency Shifter**, **Glitch Repeater / Freeze**, **Slicer**, **Retrorizer / Tape Warble**, and **Tape Stop**) plus a muted **Chromatic Tuner** in one fast, zero-reboot Box App. It is designed primarily for simple standalone single-effect use at the edge of your pedalboard or FX loop, with full **MIDI** control available when you want to integrate it into a larger rig. On startup, the bundled DSP (`UnusualFxs DSP`) is loaded into the active playing chain without overwriting your saved presets.

### Screen Previews

| Pitch Bend | Glitch Repeater |
|---|---|
| ![Pitch Bend](images/pitch.png) | ![Glitch Repeater](images/glitch.png) |

| Slicer | Retrorizer |
|---|---|
| ![Slicer](images/slicer.png) | ![Retrorizer](images/retrorizer.png) |

| Global Menu |
|---|
| ![Global Menu](images/menu.png) |

### Effects & Accent Colors

All 7 effects can be switched instantly without rebooting and toggled independently. When multiple effects are active, audio flows in fixed series order from Input to Output:

| # | Effect | Accent Color | RGB | Default MIDI ON/OFF CC |
|---:|---|---|---|---:|
| 1 | **Feedbacker** | Amber | `(255, 146, 43)` | CC 80 |
| 2 | **Pitch Bend** | Red | `(235, 65, 64)` | CC 81 |
| 3 | **Freq Shifter** | Cyan | `(34, 211, 238)` | CC 82 |
| 4 | **Glitch Repeater** | Green | `(46, 204, 113)` | CC 83 |
| 5 | **Slicer** | Blue | `(55, 145, 242)` | CC 84 |
| 6 | **Retrorizer** | Yellow | `(234, 179, 8)` | CC 85 |
| 7 | **Tape Stop** | Purple | `(168, 85, 247)` | CC 86 |
| — | **Chromatic Tuner** | White | `(244, 246, 240)` | CC 87 |

### Controls

| Action | Effect Screen | Global Menu / MIDI Settings |
|---|---|---|
| **Enc1 Turn** | Select parameter (vertical scroll) | Select item |
| **Enc1 Click** | — | Open item |
| **Enc1 Double** | Open Global Menu | Back |
| **Enc1 Long** | Toggle Key Lock | Toggle Key Lock |
| **Enc2 Turn** | Edit value (1/3/8x speed acceleration) | Edit MIDI CC / setting |
| **Enc2 Click** | Toggle current effect ON/OFF | Back |
| **Footswitch** | Toggle current effect ON/OFF | — |

### Key Lock, LED, Auto-Save, Reset Defaults & Chromatic Tuner

- **State & Indicators**: Switching screens preserves every effect's ON/OFF state. Small colored bars next to the `ON/OFF` badge indicate any other active effects in chain order.
- **LED**: Lights in the active effect's accent color (the current effect if active, otherwise the first active effect in the chain; off when all effects are bypassed or in Tuner).
- **Key Lock**: Prevents accidental parameter edits while keeping ON/OFF switching and MIDI active. While locked, normal text dims and a high-contrast `LOCKED` badge is shown.
- **Input Peak Monitor**: Monitors raw input level on all non-Tuner screens (even when all effects are bypassed) and displays a red `! INPUT PEAK !` warning banner in the footer when clipping occurs.
- **Auto-Save & Reset Defaults**: All effect parameters, last selected effect, MIDI settings, A4 reference, and `MultiFxMode` are automatically saved shortly after editing. For live safety, all effects always start **OFF** on boot. Use **Global Menu -> Reset Defaults** (with confirmation) to restore factory defaults at any time.
- **Chromatic Tuner**: Mutes guitar output and displays note name, ±50 cent needle meter, and a pitch-deviation strobe-style indicator bar. Turn **Enc2** to adjust the A4 reference (`425.0–455.0 Hz` in `0.1 Hz` steps, default `440.0 Hz`, persisted).

### Parameters

#### 1. Feedbacker (Acoustic Feedback)
Amp-like sympathetic feedback model with 3 prime delay lines, in-loop tone shaping, soft-clip drive, and energy-latched silence guard.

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

#### 2. Pitch Bend
Momentary whammy-style pitch sweep with real-time red progress bar and semitone (`NOW`) readout.

| Parameter | Range | Default |
|---|---|---|
| Shift | -24 – +24 st | +12 st |
| Rise | 10 – 2,000 ms | 200 ms |
| Return | 10 – 2,000 ms | 200 ms |
| Mix | 0 – 100 % | 100 % |
| Curve | -100 – +100 % (0 = linear) | 0 % |
| Level | -24.0 – +12.0 dB (0.1 dB step) | 0.0 dB |

#### 3. Freq Shifter (Frequency Shifter)
Hilbert-transform single-sideband frequency shifter for metallic, ring-mod, and sci-fi sweeps.

| Parameter | Range | Default |
|---|---|---|
| Shift | -1,000 – +1,000 Hz | 120 Hz |
| Rise | 10 – 2,000 ms | 150 ms |
| Return | 10 – 2,000 ms | 150 ms |
| Feedback | 0 – 95 % | 20 % |
| Mix | 0 – 100 % | 100 % |
| Level | -24.0 – +12.0 dB (0.1 dB step) | 0.0 dB |

#### 4. Glitch Repeater (Stutter / Reverse / Freeze / Scatter)
Momentary micro-looper and chord freezer that captures the audio immediately preceding ON and loops it with speed pitch-shift, jitter, decay, and independent Dry/Wet controls.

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

#### 5. Slicer
16-step rhythmic gate with live step visualizer.

| Parameter | Range | Default |
|---|---|---|
| Pattern | 1/32, 1/16, 1/8, Syncopation, Gallop, Break | 1/16 |
| Clock | BPM / ms | BPM |
| BPM | 40 – 300 (Clock = BPM) | 120 |
| Time | 10 – 2,000 ms (Clock = ms, 1/4-note duration) | 500 ms |
| Level | -24.0 – +12.0 dB (0.1 dB step) | 0.0 dB |

#### 6. Retrorizer (Radio / Lo-Fi + Tape Warble)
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

#### 7. Tape Stop
Turntable/tape deceleration with **Stop** (instant recovery), **Stop/Start** (spin-up recovery on OFF at any timing), **Bounce**, and **Half-Speed** modes, with real-time purple fill animation.

| Parameter | Range | Default |
|---|---|---|
| Mode | Stop / Stop/Start / Bounce / Half | Stop |
| Stop Time | 50 – 2,000 ms | 450 ms |
| Start Time | 0 – 2,000 ms (0 = instant / Stop Time fallback in Stop/Start) | 200 ms |
| Curve | -100 – +100 % | 0 % |
| Mix | 0 – 100 % | 100 % |
| Level | -24.0 – +12.0 dB (0.1 dB step) | 0.0 dB |

### MIDI & Multi-Effect Use

While UnusualFxs is built around simple single-effect operation, all 7 effects run in the DSP chain and can also be combined when needed via MIDI or the optional `MultiFxMode`.

#### MIDI Control & Tempo Sync

![MIDI Settings](images/midi.png)

- Open **Global Menu -> MIDI Settings** to configure independent CCs for all 7 effects and the **Chromatic Tuner** (default CC 87).
- **ON/OFF** CCs treat `0–63` as OFF and `64–127` as ON. MIDI works regardless of which screen is currently displayed; assigning the same CC to multiple effects controls them together.
- Sending the **Tuner CC** (`64–127`) enters the muted Chromatic Tuner from any screen; sending `0–63` exits Tuner and restores all active effects.
- Each parameter can be mapped to CC `0–127` (`--` = unassigned). Reusing a CC within the same effect automatically clears its previous assignment.
- **Tempo Sync** (available on all 6 time-based effects; excludes Retrorizer) locks to incoming MIDI Clock (`0xF8`):
  - **Slicer / Glitch Repeater**: automatically follows external BPM while clock is present.
  - **Feedbacker / Pitch Bend / Freq Shifter / Tape Stop**: scales Rise/Return (and Stop/Start Time) relative to 120 BPM (e.g. `200 ms` at `100 BPM` becomes `240 ms`) and reverts when clock stops.

#### Optional: MultiFxMode (OFF by default)

![Chain View](images/chain.png)

- For multi-effect pedalboard workflows, you can enable **MultiFxMode** in Global Menu (default `OFF`, persisted across reboots).
- When enabled, a 7-column pedalboard chain view (`OUT <- IN`, right-to-left) lets you browse pedals with **Enc1 Turn**, toggle ON/OFF directly with **Enc2 Click** or the **Footswitch**, and click **Enc1** to jump into a pedal's parameter screen (click **Enc1** again to return to the chain view). Pitch Bend, Retrorizer, and Tape Stop animate their column fill bottom-to-top in real time.

### Build, Verify & Install

```powershell
./projects/unusual-fxs/verify.ps1 -Preview
```

Runs all 11 host unit test suites, `resona-lab check`, DSP `.rpk` build, Box App `.rpk` build, and screen preview generation. To install on RESONA BOX, open `projects/unusual-fxs` in **Resona Lab** and click **Install on Box** (or bundle via `resona-lab app bundle` for Creator Lab Community upload).

### License

- Copyright © 2026 n-s-lab.tokyo
- Licensed under the **GNU General Public License v3.0 (GPL-3.0)** — see [LICENSE](LICENSE) and the source repository at [https://github.com/ta-sato-nslab/RESONABOX-UnusualFxs](https://github.com/ta-sato-nslab/RESONABOX-UnusualFxs).
- Built with the **Resona SDK** (Copyright © 2026 Livtra Technology Co., Ltd., licensed under GNU GPL-3.0).

---

## 日本語

**めったに使わない特殊効果のエフェクトを、ボードの端に置いた RESONA BOX で実現。**

UnusualFxs は、7系統の個性的な特殊エフェクト（**Feedbacker / Pitch Bend / Freq Shifter / Glitch Repeater / Slicer / Retrorizer / Tape Stop**）とミュート付き **クロマチックチューナー** を1つの Box App に凝縮しました。基本は単体エフェクトとしてのシンプルな運用を想定しつつ、必要に応じて **MIDI 連携** にも対応した設計です。アプリ起動時に付属 DSP（`UnusualFxs DSP`）を演奏チェーンへ自動ロードし、保存済みプリセット枠への書き込みは行いません。

### 画面プレビュー

| Pitch Bend | Glitch Repeater |
|---|---|
| ![Pitch Bend](images/pitch.png) | ![Glitch Repeater](images/glitch.png) |

| Slicer | Retrorizer |
|---|---|
| ![Slicer](images/slicer.png) | ![Retrorizer](images/retrorizer.png) |

| グローバルメニュー |
|---|
| ![グローバルメニュー](images/menu.png) |

### エフェクト一覧とテーマカラー

7つのエフェクトは再起動なしで瞬時に切り替えでき、それぞれ独立して ON/OFF できます。複数同時に有効な場合は以下の順序（入力側→出力側）で直列処理されます。

| 順 | エフェクト | テーマカラー | RGB | 既定 MIDI ON/OFF CC |
|---:|---|---|---|---:|
| 1 | **Feedbacker** | Amber | `(255, 146, 43)` | CC 80 |
| 2 | **Pitch Bend** | Red | `(235, 65, 64)` | CC 81 |
| 3 | **Freq Shifter** | Cyan | `(34, 211, 238)` | CC 82 |
| 4 | **Glitch Repeater** | Green | `(46, 204, 113)` | CC 83 |
| 5 | **Slicer** | Blue | `(55, 145, 242)` | CC 84 |
| 6 | **Retrorizer** | Yellow | `(234, 179, 8)` | CC 85 |
| 7 | **Tape Stop** | Purple | `(168, 85, 247)` | CC 86 |
| — | **クロマチックチューナー** | White | `(244, 246, 240)` | CC 87 |

### 基本操作

| 操作 | エフェクト画面 | グローバルメニュー / MIDI設定 |
|---|---|---|
| **Enc1 を回す** | パラメータを選択（縦スクロール対応） | 項目を選択 |
| **Enc1 を短押し** | — | 項目を開く |
| **Enc1 をダブルタップ** | グローバルメニューを開く | 前の画面へ戻る |
| **Enc1 を長押し** | キーロック切替 | キーロック切替 |
| **Enc2 を回す** | 値を変更（回転速度に応じて 1/3/8 倍速） | MIDI CC / 設定値を変更 |
| **Enc2 を短押し** | 表示中のエフェクトを ON/OFF | 前の画面へ戻る |
| **フットスイッチ** | 表示中のエフェクトを ON/OFF | — |

### キーロック・LED・自動保存・初期化・チューナー

- **状態保持とアクティブ表示**: 画面を切り替えても各エフェクトの ON/OFF 状態は保持されます。他のエフェクトが同時に ON のときは、`ON/OFF` バッジ横にチェーン順で小さなカラーバーが表示されます。
- **LED**: 有効なエフェクトのテーマカラーで点灯します（表示中のエフェクトが ON ならその色、そうでなければチェーン先頭の ON エフェクトの色。すべて OFF またはチューナー中は消灯）。
- **キーロック**: 誤操作によるパラメータ変更を防ぎつつ、ON/OFF 切替と MIDI 入力はそのまま使えます。ロック中は通常文字のトーンを暗くし、高コントラストな `LOCKED` バッジを表示します。
- **入力ピーク監視**: チューナー以外の全画面で入力レベルを常時監視（全エフェクト OFF 時も監視）し、過大入力を検出すると画面下部に赤色の `! INPUT PEAK !` 警告バナーを表示します。
- **自動保存と初期化（Reset Defaults）**: 各エフェクトのパラメータ、最後に選択したエフェクト、MIDI 設定、A4 基準周波数、および `MultiFxMode` は編集後に自動保存されます。ライブでの安全のため、起動時はすべてのエフェクトが **OFF** から始まります。グローバルメニューの **Reset Defaults**（確認画面付き）からいつでも工場出荷状態へ戻せます。
- **クロマチックチューナー**: ギター出力をミュートし、音名・±50 セント針式メーター・音程偏差に応じたストロボ風インジケーターを表示します。**Enc2** を回すと A4 基準周波数（`425.0〜455.0 Hz`、0.1 Hz 刻み、初期値 `440.0 Hz`、保存対象）を調整できます。

### エフェクト別パラメータ

#### 1. Feedbacker（アコースティック・フィードバック）
3系統のディレイライン、ループ内トーンシェイピング、ソフトクリップ・ドライブ、および無音誤発振を防ぐエネルギーラッチ式ガードを備えたアンプ風フィードバックモデルです。

| パラメータ | 範囲 | 初期値 |
|---|---|---|
| Feedback | 0〜100 % | 80 % |
| Tone | 0〜100 % | 55 % |
| Low Cut | 80〜600 Hz | 160 Hz |
| Drive | 0〜100 % | 50 % |
| Rise | 0.1〜10.0 s | 3.0 s |
| Return | 50〜2,000 ms | 50 ms |
| Mix | 0〜100 % | 100 % |
| Level | -24.0〜+12.0 dB（0.1 dB 刻み） | 0.0 dB |

#### 2. Pitch Bend
ワーミー風のモメンタリー・ピッチスイープです。スイープ量に応じた赤の背景ゲージと現在の変化量（`NOW`）をリアルタイム表示します。

| パラメータ | 範囲 | 初期値 |
|---|---|---|
| Shift | -24〜+24 st | +12 st |
| Rise | 10〜2,000 ms | 200 ms |
| Return | 10〜2,000 ms | 200 ms |
| Mix | 0〜100 % | 100 % |
| Curve | -100〜+100 %（0 は直線） | 0 % |
| Level | -24.0〜+12.0 dB（0.1 dB 刻み） | 0.0 dB |

#### 3. Freq Shifter（周波数シフター）
ヒルベルト変換による単側波帯周波数シフターです。金属的な倍音変化、リングモジュレーター風、SF 的なスイープ効果を作れます。

| パラメータ | 範囲 | 初期値 |
|---|---|---|
| Shift | -1,000〜+1,000 Hz | 120 Hz |
| Rise | 10〜2,000 ms | 150 ms |
| Return | 10〜2,000 ms | 150 ms |
| Feedback | 0〜95 % | 20 % |
| Mix | 0〜100 % | 100 % |
| Level | -24.0〜+12.0 dB（0.1 dB 刻み） | 0.0 dB |

#### 4. Glitch Repeater（グリッチ／スタッター／フリーズ）
ON 直前の音を瞬時にキャプチャして繰り返し再生するマイクロルーパー＆コードフリーズです。速度ピッチ変化、ジッター、減衰、独立した Dry/Wet バランスを備えます。

| パラメータ | 範囲 | 初期値 |
|---|---|---|
| Mode | Repeat / Reverse / Freeze / Scatter | Repeat |
| Clock | BPM / ms | BPM |
| BPM | 40〜300（Clock = BPM 時） | 120 |
| Div | 1/4, 1/8, 1/16, 1/32, 1/64（Clock = BPM 時） | 1/16 |
| Length | 10〜500 ms（Clock = ms 時） | 125 ms |
| Speed | -12〜+12 st | 0 st |
| Jitter | 0〜100 % | 0 % |
| Decay | 0〜100 % | 100 % |
| Dry | 0〜100 % | 0 % |
| Wet | 0〜100 % | 100 % |
| Level | -24.0〜+12.0 dB（0.1 dB 刻み） | 0.0 dB |

#### 5. Slicer
ライブ動作する16ステップビジュアライザー付きのリズミックゲートです。

| パラメータ | 範囲 | 初期値 |
|---|---|---|
| Pattern | 1/32, 1/16, 1/8, Syncopation, Gallop, Break | 1/16 |
| Clock | BPM / ms | BPM |
| BPM | 40〜300（Clock = BPM 時） | 120 |
| Time | 10〜2,000 ms（Clock = ms 時、4分音符の長さ） | 500 ms |
| Level | -24.0〜+12.0 dB（0.1 dB 刻み） | 0.0 dB |

#### 6. Retrorizer（ラジオ／ローファイ＋テープワブル）
帯域制限によるラジオ／電話ボイス、非対称サチュレーション、ビット／サンプルレートクラッシュ、任意のデュアル LFO テープワブル、ドロップアウトに加え、OFF 時にドライ音へ滑らかに戻る `Off Time`（黄色のリアルタイムゲージ連動）を備えます。

| パラメータ | 範囲 | 初期値 |
|---|---|---|
| Band | Wide / Radio / Phone / Lo-Fi | Radio |
| Low Cut | 60〜1,200 Hz | 300 Hz |
| High Cut | 800〜12,000 Hz | 3,200 Hz |
| Drive | 0〜100 % | 25 % |
| Crush | 0〜100 % | 0 % |
| Warble | 0〜100 % | 0 % |
| Rate | 0.2〜8.0 Hz | 1.5 Hz |
| Dropout | 0〜100 % | 0 % |
| Mix | 0〜100 % | 100 % |
| Off Time | OFF (0) / 0.1〜20.0 s | OFF |
| Level | -24.0〜+12.0 dB（0.1 dB 刻み） | 0.0 dB |

#### 7. Tape Stop
ターンテーブル／テープの減速停止エフェクトです。**Stop**（OFF 時即時復帰）、**Stop/Start**（任意のタイミングで OFF にすると加速復帰）、**Bounce**、**Half** の4モードを備え、紫色のリアルタイムゲージが連動します。

| パラメータ | 範囲 | 初期値 |
|---|---|---|
| Mode | Stop / Stop/Start / Bounce / Half | Stop |
| Stop Time | 50〜2,000 ms | 450 ms |
| Start Time | 0〜2,000 ms（0 は即時復帰／Stop/Start 時は Stop Time で代替） | 200 ms |
| Curve | -100〜+100 % | 0 % |
| Mix | 0〜100 % | 100 % |
| Level | -24.0〜+12.0 dB（0.1 dB 刻み） | 0.0 dB |

### MIDI と複数同時利用

基本は単体エフェクトとしてのシンプルな運用を想定していますが、7系統すべてが DSP チェーン上で独立稼働しており、MIDI 連携や任意の `MultiFxMode` による複数同時利用にも対応します。

#### MIDI 制御とテンポ同期

![MIDI 設定](images/midi.png)

- グローバルメニューの **MIDI Settings** サブメニューから、7エフェクトと **クロマチックチューナー**（既定 CC 87）それぞれ独立して MIDI 設定を保存できます。
- **ON/OFF** は値 `0〜63` が OFF、`64〜127` が ON です。表示中の画面に関係なく全エフェクトへ届き、同じ CC を複数エフェクトに割り当てると同時に制御できます。
- **Tuner CC**（既定 CC 87）に `64〜127` を送るとどの画面からでもミュート付きチューナーへ入り、`0〜63` を送ると元の画面とエフェクト状態へ復帰します。
- 各パラメータには CC `0〜127` を割り当て可能です（`--` は未割り当て）。同じエフェクト内で重複する CC を割り当てると、前の割り当てが自動解除されます。
- **Tempo Sync**（Retrorizer を除く6エフェクト対応）を ON にすると、MIDI クロック（`0xF8`）受信中のみテンポ同期します。
  - **Slicer / Glitch Repeater**: 受信 BPM を自動適用します。
  - **Feedbacker / Pitch Bend / Freq Shifter / Tape Stop**: Rise / Return（および Stop Time / Start Time）を 120 BPM 基準として受信 BPM に換算し、クロックが途切れると本体設定へ戻ります。

#### 任意機能: MultiFxMode（初期値 OFF）

![チェーン画面](images/chain.png)

- 複数エフェクトを画面上で俯瞰したい場合は、グローバルメニューの **MultiFxMode**（初期値 `OFF`、保存対象）を `ON` にすることで、ペダルボード慣習の **右（入力）→左（出力）** の7列チェーン画面を利用できます。
- チェーン画面では **Enc1 回転** でフォーカス移動、**Enc2 短押し／フットスイッチ** で直接 ON/OFF、**Enc1 短押し** でパラメータ編集画面との行き来が可能です。Pitch Bend・Retrorizer・Tape Stop は列の下から上へリアルタイムにゲージが伸びます。

### ビルド・検証・導入

```powershell
./projects/unusual-fxs/verify.ps1 -Preview
```

11系統の単体テスト、`resona-lab check`、DSP `.rpk` ビルド、Box App `.rpk` ビルド、画面プレビュー生成を一括実行します。実機へ導入するときは **Resona Lab** で `projects/unusual-fxs` を開き、**Install on Box** を実行してください（Creator Lab コミュニティ公開用バンドルは `resona-lab app bundle` で作成できます）。

### ライセンス

- Copyright © 2026 n-s-lab.tokyo
- 本プロジェクトは **GNU General Public License v3.0 (GPL-3.0)** の下でライセンスされています（詳細は [LICENSE](LICENSE) およびソースリポジトリ [https://github.com/ta-sato-nslab/RESONABOX-UnusualFxs](https://github.com/ta-sato-nslab/RESONABOX-UnusualFxs) を参照）。
- **Resona SDK**（Copyright © 2026 Livtra Technology Co., Ltd.、GNU GPL-3.0 ライセンス）を使用して構築されています。
