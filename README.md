# ReviComp DS

Versatile compressor by keiso with switched ratios, an opto-style
10:1 mode, Dist 2 / Dist 3 colour and detector shaping. This is a
behavioural model of that class of hardware, not a circuit clone.

- Switched ratios 1:1 / 2:1 / 3:1 / 4:1 / 6:1 / 10:1 / 20:1 / Crush,
  with a knee that softens at low ratios and hardens at high ratios
- 10:1 is an opto-style mode: blended optical-feel attack and a
  two-stage release with a longer tail (simplified; not the
  history-dependent optical memory of ReviComp 2A)
- Attack 50 us - 50 ms and Release 50 ms - 3.5 s (log), Input /
  Output, Aggressive curve (altered, more aggressive ratio curve)
- Dist modes: Off / Dist 2 (even-order, tube-like) / Dist 3
  (odd-order, tape-like); amount follows Input; only the distortion
  stage is 2x oversampled
- Detector-only shaping: Audio HP (detector high-pass) and Band
  Emphasis (detector presence emphasis) - the audio path itself is
  not filtered by either switch
- Stereo-linked gain reduction (fixed), Mix (default 100 %),
  ON/OFF with a ~40 ms crossfade (DSP keeps running while bypassed),
  vertical GR meter with a 0 to -20 dB scale
- 14 factory presets, user preset save/delete ("User: <name>"),
  A/B comparison with A->B copy (persisted in the DAW project)

In the ReviComp series, the 76 is the fast/aggressive FET unit and
the 2A is the smooth optical leveller; the DS is the all-rounder
that ranges across both territories plus colour and detector
shaping in one unit.

Formats: VST3 / AU / Standalone (JUCE 8.0.10).
Minimum macOS: Intel 10.13 or later / Apple Silicon 11 or later
(deployment target 10.13, verified with vtool after a Mac build).

Status: v1.0.0 Mac build succeeded on GitHub Actions
(2026-12-14, Run #1: https://github.com/keiso2026/revicomp-ds-plugin/actions/runs/49283742791 ).
Artifact: ReviCompDS-macOS (12.6 MB). Minimum macOS verified with
vtool for VST3 / AU / Standalone: Intel 10.13 / Apple Silicon 11.0.
DAW check by the user is still pending.
See SPEC.md and PROGRESS.md.

## インストール（Macビルド後）

| ファイル | コピー先 |
|---|---|
| `ReviComp DS.vst3` | `~/Library/Audio/Plug-Ins/VST3/` |
| `ReviComp DS.component` | `~/Library/Audio/Plug-Ins/Components/` |

すでに古い版が入っている場合は、先に古い版を削除してからコピーしてください。

隔離属性を外します（未署名ビルドのため必要）。そのままコピー＆ペーストで使えます。

```sh
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"ReviComp DS.vst3"
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"ReviComp DS.component"
```

#### 毎回コマンドを入力しなくて済む方法（Automator のフォルダアクション）

一度設定しておくと、プラグインをコピー先フォルダへ入れた時点で隔離属性が自動で外れるので、上のコマンドを毎回入力しなくて済みます。

1. Automator を起動し、新規書類で「フォルダアクション」を選びます
2. 画面上部で、対象フォルダに `~/Library/Audio/Plug-Ins/VST3` を指定します
3. 左側のライブラリから「シェルスクリプトを実行」を右側へドラッグします
4. シェルは `/bin/bash`、**入力の引き渡し方法は「引数として」に変更**します（「stdinへ」のままだとファイル名が渡らず、動きません）
5. スクリプト欄に次を貼り付けます

```sh
for f in "$@"
do
    case "$f" in
        *.vst3|*.component)
            xattr -dr com.apple.quarantine "$f"
            ;;
    esac
done
```

6. 名前を付けて保存します（例：`VST3検疫解除`）
7. AU（`.component`）も使う場合は、対象フォルダを `~/Library/Audio/Plug-Ins/Components` にした同じフォルダアクションをもう1つ作ります

注意：このフォルダへ入れた `.vst3` / `.component` は、出所を問わず自動で隔離属性が外れます。自分でビルドしたものや、信頼できる入手先のものだけを入れてください。DAW で認識されないときは、上のコマンドを手動で実行してください。

最後に DAW でプラグインを再スキャンしてください。

## Licence

AGPLv3. See LICENSE.
