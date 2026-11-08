
# atelier-yumia-mods

ユミアのアトリエ（Steam 版）向けの Mod 集です。


## YumiaCamera

フィールドと戦闘のカメラについて、視野角と距離を倍率で変更する Mod です。フィールドではカメラの回転速度、見下ろせる限界、回転の中心にする高さ、スティックの遊びの広さも変更でき、見上げたときにキャラクターが画面から外れる動きを無効にすることもできます。写真モードでカメラを近づけたり角度をつけたりしたときにキャラクターが消える処理を無効にすることもできます。マップ画面では、右スティックで地図の表示範囲を動かせるようにできます。戦闘では、コントローラーのガードと交代のボタンを入れ替えることもできます。また、ゲーム本体の不具合で特定の場面になると落ちる問題を修正します。設定ファイルはゲーム起動中に保存すると自動で再読み込みされるため、ゲームを見ながら調整できます。

フィールドでは壁際でカメラが寄る動作やズーム操作など、ゲーム本来のカメラ挙動を保ったまま距離を変更します。戦闘では必殺技などの演出カメラにも倍率が適用され、カメラ距離を大きくすると演出中に壁や地形を突き抜けて見える場合があります。

### インストール

ビルド済みの `YumiaCamera.dll` を `dinput8.dll` に改名し、`YumiaCamera.ini` と一緒にゲームフォルダ（`Atelier_Yumia.exe` がある場所）へ置きます。

Ultimate ASI Loader（`.asi` ファイルを読み込む Mod ローダー）を使っている場合は、`YumiaCamera.dll` を `YumiaCamera.asi` に改名して置きます。AtelierYumiaFix など ASI Loader を使う他の Mod と併用する場合はこちらの方法になります。

Steam Deck や Linux で動かす場合は、Steam の起動オプションに `WINEDLLOVERRIDES="dinput8=n,b" %command%` を追加します。

### 設定

`YumiaCamera.ini` の倍率を変更します。1.0 がゲーム本来の値で、1.2 なら 20% 増加します。

```ini
[Field]
FovMultiplier = 1.0
DistanceMultiplier = 1.0
RotationSpeedMultiplier = 1.0
RotationAcceleration = 0.0
RotationAccelerationTime = 1.0
RotationInertiaTime = 0.0
TargetHeightMultiplier = 1.0
LookDownLimitExtension = 0
DisableLookUpRaise = 0
StickDeadZoneMultiplier = 1.0

[Battle]
FovMultiplier = 1.0
DistanceMultiplier = 1.0
SwapGuardAndSwitch = 0

[PhotoMode]
KeepCharacterVisible = 0

[Map]
RightStickScrollSpeed = 0.0
```

`RotationSpeedMultiplier` は、ゲームのオプションで設定したカメラ速度に対する倍率です。`RotationAcceleration` を設定すると、カメラを回し続けたときに `RotationAccelerationTime` 秒かけて速度が上がります。たとえば 0.5 なら、回し始めから 1 秒後に 1.5 倍の速度になります。`RotationInertiaTime` を設定すると、スティックを離した後もカメラがすぐには止まらず、回していた速さによらず `RotationInertiaTime` 秒かけて減速して止まります。

`TargetHeightMultiplier` は、カメラが回転の中心にする点の高さの倍率です。ゲーム本来はキャラクターの頭のあたりが中心で、0 にすると足元が中心になります。

`LookDownLimitExtension` は、カメラで見下ろせる限界を広げる角度です。カメラの向きが反転しないよう、85 度より先には広がりません。

`DisableLookUpRaise` を 1 にすると、上を向いたときにカメラの向く先が頭の上へ持ち上がらなくなります。ゲーム本来は少し上を向いただけで画面が空で埋まり、キャラクターが画面の外へ出ますが、この設定ではキャラクターを画面に残したまま見上げます。

`StickDeadZoneMultiplier` は、スティックを倒してもカメラが回らない範囲（遊び）の倍率です。ゲーム本来はスティックをある程度倒すまでカメラが回らないため、小さくするとわずかに倒しただけで回り始め、細かい調整がしやすくなります。0 にすると遊びがなくなりますが、スティックを離していてもカメラが少しずつ回る場合があります。

`SwapGuardAndSwitch` を 1 にすると、戦闘中のコントローラーのガード（LT）と交代（RT）のボタンが入れ替わります。キーボードとマウスの割り当ては変わりません。

`KeepCharacterVisible` を 1 にすると、写真モードでカメラを近づけてもキャラクターがフェードせず、カメラの角度によって消えることもなくなります。

`RightStickScrollSpeed` を設定すると、マップ画面で右スティックを倒した方向へ地図の表示範囲が動きます。ゲーム本来はカーソルを画面端まで動かさないと表示範囲が動きませんが、この設定ではカーソルの位置によらず動かせます。1.0 でカーソルを画面端の外へ動かしたときと同じ速さになり、0 で無効になります。

ゲーム本体には、一時的なデータ用のメモリを広げるときに古いメモリを解放しない不具合と、扱うデータが多い場面でそのメモリに収まらなくなる不具合があり、特定の場面でゲームが落ちます。この Mod は設定によらず、古いメモリを解放し、収まらない分を別のメモリで確保して、落ちないようにします。

AtelierYumiaFix の FOV 設定と併用すると倍率が重なって適用されるため、どちらか一方の視野角を 1.0 にしてください。

動作状況はゲームフォルダの `YumiaCamera.log` に記録されます。ゲームのアップデートでフックに失敗した場合は、このログに失敗した箇所が出力されます。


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

`mise run install` は `YUMIA_CAMERA_LOADER` が `dinput8` なら `dinput8.dll`、`asi` なら `YumiaCamera.asi` として配置します。`YumiaCamera.ini` は既に存在する場合は上書きしません。


## クレジット

フィールドと戦闘の視野角を変更する箇所と、写真モードでカメラの角度によってキャラクターが消える処理は [AtelierYumiaFix](https://github.com/Lyall/AtelierYumiaFix)（MIT License）の解析結果を参考にしています。
