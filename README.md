
# atelier-yumia-mods

ユミアのアトリエ（Steam 版）向けの Mod 集です。


## YumiaCamera

カメラや操作、画面の表示などを設定ファイルで変更する Mod です。変更できる内容は次のとおりです。

- フィールドのカメラ: 視野角、距離、回す速さと加速、回転の中心の高さ、見下ろせる角度、スティックの遊び、見上げたときの挙動
- 戦闘: カメラの視野角と距離、ガードと交代のボタンの入れ替え
- 写真モード: カメラを近づけてもキャラクターが消えないようにする
- マップ: 右スティックでのスクロール、釣りポイントの表示、縮小時のファストトラベル地点の表示、縮小できる範囲の拡大
- ハウジング: エリア外への移動、キャラクターの非表示、設備を置ける拠点と数の制限の解除
- ショップ: トレード後のセリフのスキップ
- 画面全体: 周辺減光の強さ

設定ファイルの変更は、ゲーム起動中でもすぐに反映されます。

また、場面によってゲームが強制終了するゲーム本体の不具合も修正します。

### インストール

ビルド済みの `YumiaCamera.dll` を `dinput8.dll` に改名し、`YumiaCamera.ini` と一緒にゲームフォルダ（`Atelier_Yumia.exe` がある場所）へ置きます。

Ultimate ASI Loader（`.asi` ファイルを読み込む Mod ローダー）を使っている場合は、`YumiaCamera.dll` を `YumiaCamera.asi` に改名して置きます。AtelierYumiaFix など、ASI Loader を使う他の Mod と併用する場合はこの方法で置きます。

Steam Deck や Linux で動かす場合は、Steam の起動オプションに `WINEDLLOVERRIDES="dinput8=n,b" %command%` を追加します。

動作状況はゲームフォルダの `YumiaCamera.log` に記録されます。ゲームのアップデート後に動かなくなった機能があれば、このログで確認できます。

### 設定

`YumiaCamera.ini` の値を変更します。倍率は 1.0 がゲーム本来の値です。値が 0 か 1 の項目は、1 で有効になります。

#### フィールドのカメラ（`[Field]`）

| 項目 | 既定値 | 範囲 | 内容 |
| --- | --- | --- | --- |
| `FovMultiplier` | 1.0 | 0.2 から 3.0 | 視野角の倍率 |
| `DistanceMultiplier` | 1.0 | 0.1 から 10.0 | カメラ距離の倍率 |
| `RotationSpeedMultiplier` | 1.0 | 0.1 から 10.0 | カメラを回す速さの倍率 |
| `RotationAcceleration` | 0.0 | 0 から 5.0 | カメラを回し続けたときの加速（1.0 で最大 2 倍の速さ） |
| `RotationAccelerationTime` | 1.0 | 0.1 から 5.0 | 最大の速さになるまでの秒数 |
| `RotationInertiaTime` | 0.0 | 0 から 1.0 | スティックを離してからカメラが止まるまでの秒数 |
| `TargetHeightMultiplier` | 1.0 | 0 から 2.0 | カメラが回る中心の高さの倍率（0 で足元） |
| `LookDownLimitExtension` | 0 | 0 から 90 | 見下ろせる角度を広げる（度） |
| `DisableLookUpRaise` | 0 | 0 か 1 | 見上げてもキャラクターが画面から外れなくなる |
| `StickDeadZoneMultiplier` | 1.0 | 0 から 1.0 | スティックの遊びの倍率（小さくすると少し倒しただけでカメラが回る） |

#### 戦闘（`[Battle]`）

| 項目 | 既定値 | 範囲 | 内容 |
| --- | --- | --- | --- |
| `FovMultiplier` | 1.0 | 0.2 から 3.0 | 視野角の倍率 |
| `DistanceMultiplier` | 1.0 | 0.1 から 10.0 | カメラ距離の倍率（大きくすると必殺技の演出中に壁を突き抜けて見えることがある） |
| `SwapGuardAndSwitch` | 0 | 0 か 1 | コントローラーのガード（LT）と交代（RT）のボタンを入れ替える |

AtelierYumiaFix の視野角の設定と併用すると効果が重なるため、どちらかの視野角を 1.0 にしてください。

#### 写真モード（`[PhotoMode]`）

| 項目 | 既定値 | 範囲 | 内容 |
| --- | --- | --- | --- |
| `KeepCharacterVisible` | 0 | 0 か 1 | カメラを近づけてもキャラクターが消えなくなる |

#### マップ（`[Map]`）

| 項目 | 既定値 | 範囲 | 内容 |
| --- | --- | --- | --- |
| `RightStickScrollSpeed` | 0.0 | 0 から 5.0 | 右スティックでマップをスクロールする速さ（0 で無効） |
| `ShowFishingSpots` | 0 | 0 か 1 | マップに釣りポイントが表示されるようになる（マップを開き直すと反映） |
| `KeepFastTravelVisible` | 0 | 0 か 1 | マップを縮小してもファストトラベル地点が表示されたままになる |
| `ZoomOutMultiplier` | 1.0 | 1.0 から 10.0 | マップをより縮小できるようにする倍率（2.0 で 2 倍まで、マップ全体が収まる大きさが限度） |

#### ハウジング（`[Housing]`）

| 項目 | 既定値 | 範囲 | 内容 |
| --- | --- | --- | --- |
| `MoveOutsideArea` | 0 | 0 か 1 | ハウジング中にエリアの外へ出られるようになる |
| `HideCharacter` | 0 | 0 か 1 | ハウジング中にキャラクターが非表示になる |
| `IgnoreBaseType` | 0 | 0 か 1 | 温室や倉庫などの設備を、どの拠点にもいくつでも置けるようになる |

#### ショップ（`[Shop]`）

| 項目 | 既定値 | 範囲 | 内容 |
| --- | --- | --- | --- |
| `SkipTradeTalk` | 0 | 0 か 1 | トレード後のセリフを決定ボタンで飛ばせるようになる |

#### 画面全体（`[Graphics]`）

| 項目 | 既定値 | 範囲 | 内容 |
| --- | --- | --- | --- |
| `VignetteStrength` | 1.0 | 0 から 2.0 | 画面の四隅を暗くする効果（周辺減光）の強さの倍率（0 で無効） |


## 開発

### 必要なもの

- Visual Studio 2022 Build Tools（C++ によるデスクトップ開発）
- mise

### ビルドとインストール

リポジトリ直下に `mise.local.toml` を作り、ゲームのインストール先を `YUMIA_DIR` に設定します。`mise.local.toml` は Git の管理対象外です。

```toml
[env]
YUMIA_DIR = "C:/Program Files (x86)/Steam/steamapps/common/Atelier Yumia"
```

その後、次のコマンドを実行します。ビルド時に依存ライブラリの safetyhook（関数フックライブラリ）を GitHub から取得します。

```bash
# mise を有効化したシェルで実行する
mise install

# ビルドのみ（build/yumia-camera/Release/YumiaCamera.dll が生成される）
mise run build

# ビルドしてゲームフォルダへ配置
mise run install

# ゲームフォルダから削除
mise run uninstall
```

`mise run install` は、`mise.toml` の `YUMIA_CAMERA_LOADER` が `dinput8` なら `dinput8.dll`、`asi` なら `YumiaCamera.asi` として配置します。`YumiaCamera.ini` は既に存在する場合は上書きしません。


## クレジット

フィールドと戦闘の視野角を変更する箇所と、写真モードでカメラの角度によってキャラクターが消える処理は [AtelierYumiaFix](https://github.com/Lyall/AtelierYumiaFix)（MIT License）の解析結果を参考にしています。
