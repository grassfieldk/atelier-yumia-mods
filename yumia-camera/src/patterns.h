// 各フック箇所のパターン
#pragma once
#include <string_view>

namespace Patterns {
// ゲーム内のカメラは「パラメータ（視野角・距離）」から毎フレーム視点位置を計算し、
// 状況によっては実際のカメラ位置からパラメータへ値を書き戻す
// 書き戻し時に倍率で割らないと倍率が累積するため、計算時に掛けて書き戻し時に割る

// フィールド: 視野角をカメラへ設定する直前（通常カメラと別モードの 2 箇所）
constexpr std::string_view FieldFov = "48 8B 98 F0 00 00 00 E8 ?? ?? ?? ?? 0F 28 C8 48 8B ?? FF D3";
// フィールド: 記録済みのカメラ状態から視野角を書き戻す箇所
constexpr std::string_view FieldFovSync = "41 0F 2E C8 7A 02 74 1F 48 8B 4B 50 E8 ?? ?? ?? ?? 48 8B 4B 50 41 B9 07 00 00 00";
// フィールド: 距離パラメータから視点位置を計算する箇所（通常カメラ）
constexpr std::string_view FieldDistance = "49 8B 4E 50 E8 ?? ?? ?? ?? 0F 28 F0 49 8B 46 28 48 85 C0 0F 84";
// フィールド: 距離パラメータから視点位置を計算する箇所（別モードのカメラ、引数で距離を受け取る）
constexpr std::string_view FieldDistanceAlt = "48 8B 41 28 44 0F 28 CB 49 8B F0 48 8B FA 48 8B D9";
// フィールド: 壁との衝突後の実距離を書き戻す箇所（距離設定関数の呼び出しが 2 つ）
constexpr std::string_view FieldDistanceCollision = "48 8B 4E 50 0F 57 C0 F3 0F 51 C2 0F 28 C8 E8 ?? ?? ?? ?? EB 22 0F 28 C2 E8 ?? ?? ?? ?? 48 8B 4E 50 0F 28 C8 E8";
// フィールド: 記録済みのカメラ状態から距離を書き戻す箇所
constexpr std::string_view FieldDistanceSync = "48 8B 4B 50 41 0F 28 CA E8 ?? ?? ?? ??";
// フィールド: 現在のカメラ位置から距離を書き戻す箇所（イベント終了時など）
constexpr std::string_view FieldDistanceCamera = "0F 28 C8 48 8B CD E8 ?? ?? ?? ?? 48 8D 15 ?? ?? ?? ?? 48 8B CE";
// フィールド: 入力から求めた 1 フレームの回転量（縦と横の 2 箇所）を読み込んだ直後
constexpr std::string_view FieldRotation = "F3 0F 10 78 ?? 41 0F 2E F8 7A 02 74 19 48 8B 4F 50 E8 ?? ?? ?? ?? 48 8B 4F 50 F3 0F 58 C7";
// フィールド: カメラデータの上下回転の限界をラジアンに変換した直後（xmm1 が見下ろす側、xmm2 が見上げる側）
constexpr std::string_view FieldPitchLimit = "F3 0F 10 50 ?? F3 0F 10 48 ?? F3 0F 59 0D ?? ?? ?? ?? F3 0F 59 15 ?? ?? ?? ?? F3 0F 5D CB";
// フィールド: 見上げる角度に応じて注視点を持ち上げる関数の冒頭（有効フラグと角度のしきい値の判定）
constexpr std::string_view FieldLookUpRaise = "80 7F 48 00 0F 84 ?? ?? ?? ?? F3 0F 10 47 40 F3 0F 59 05 ?? ?? ?? ?? 0F 2F F0 0F 83";
// フィールド: キャラクターの位置から注視点までのずれを返す関数（高さを xmm0 に読み込んだ直後）
constexpr std::string_view FieldTargetOffset = "48 8B 41 68 48 85 C0 75 31 F3 0F 10 15 ?? ?? ?? ?? 48 8B C2 F3 0F 10 0D ?? ?? ?? ?? F3 0F 10 05 ?? ?? ?? ?? F3 0F 11 02 F3 0F 11 4A 04 F3 0F 11 52 08 C7 42 0C 00 00 00 00 C3 F3 0F 10 48 38 F3 0F 10 40 34 8B 40 30 89 02 48 8B C2";
// フィールド: カメラ操作のスティックの縦横どちらかがしきい値を超えたかの判定（xmm0 が入力の絶対値、xmm8 がしきい値、2 箇所）
constexpr std::string_view FieldStickThreshold = "44 0F 2F C9 F3 0F 10 35 ?? ?? ?? ?? 0F 28 C1 76 03 0F 57 C6 F3 44 0F 10 05 ?? ?? ?? ?? 41 0F 2F C0 0F 29 7C 24 70 F3 0F 10 7C 24 20 0F 87 ?? ?? ?? ?? 44 0F 2F CF 0F 28 C7 76 03 0F 57 C6 41 0F 2F C0 0F 87";
// フィールド: スティックの入力をデッドゾーン（xmm2）の外側から曲線で立ち上げる関数の呼び出し（射撃中の横、通常の横、縦の 3 箇所）
constexpr std::string_view FieldStickCurve = "80 7B 2F 00 48 8B CB 74 13 F3 41 0F 10 14 24 E8 ?? ?? ?? ?? F3 41 0F 10 55 00 EB 0F F3 0F 10 55 00 E8 ?? ?? ?? ?? F3 41 0F 10 17 0F 28 CF 48 8B CB 44 0F 28 C0 E8";
// 戦闘: カメラの視点・注視点・視野角を読み込んだ直後
constexpr std::string_view Battle = "0F 10 40 20 0F 29 45 90 0F 10 48 30 0F 29 4D A0 48 8B 4C CF 50 F3 44 0F 10 49 40 F3 44 0F 10 51 44 48 8B 01";
// 操作名のハッシュからボタン割り当てを探す関数の冒頭
constexpr std::string_view FindKeyAssign = "8B 52 0C 4C 8B D1 49 BB B3 01 00 00 00 01 00 00 44 0F B6 CA 48 B8 25 23 22 84 E4 9C F2 CB 4C 33 C8 8B C2 4D 0F AF CB C1 E8 08 44 0F B6 C0 8B C2 4D 33 C8 C1 E8 10 4D 8B 82 C0 00 00 00";
// 写真モード: カメラの距離と角度から求めた非表示フラグ（sil）を書き込む箇所
constexpr std::string_view PhotoHide = "40 88 B3 ?? ?? ?? ?? 48 8B B4 24 ?? ?? ?? ?? 48 8B AC 24 ?? ?? ?? ?? EB ?? C6 81 ?? ?? ?? ?? 00";
// キャラクターのフェード: カメラが近いと判定したら透明度の目標を 0 にする分岐（判定が 2 系統ある）
constexpr std::string_view CameraFade = "80 7C 24 20 00 0F 57 FF 0F 85 ?? ?? ?? ?? 80 BB ?? ?? ?? ?? 00 0F 84 ?? ?? ?? ?? 48 8B 05 ?? ?? ?? ?? 33 D2 48 8B 48 40 E8";
// マップ: カーソル移動のために左スティックを読む箇所（入力管理を返す関数の呼び出しと、マップの操作割り当ての番号を含む）
constexpr std::string_view MapCursorStick = "E8 ?? ?? ?? ?? 48 8D 4D 07 33 F6 48 89 4C 24 20 4C 8D 45 BB 48 8B C8 48 89 75 07 41 B9 ?? ?? ?? ?? 48 89 75 0F 48 8D 55 B7 E8";
// マップ: カーソルの移動量を求める箇所（xmm2 が速さ、xmm7 が経過時間、xmm0 がマップ側の係数）
constexpr std::string_view MapCursorSpeed = "F3 0F 59 15 ?? ?? ?? ?? 0F 28 DF 48 8B CB F3 0F 10 83 ?? ?? ?? ?? 0F 28 CA F3 0F 59 55 ?? F3 0F 59 CE F3 0F 59 D7 F3 0F 59 CF F3 0F 59 D0 F3 0F 59 C8 E8";
// マップ: カーソルの移動処理で、スティックの入力があるか（r15b）を求めた直後
constexpr std::string_view MapCursorInput = "45 32 E4 C7 44 24 28 00 00 00 00 45 0F 57 FF C7 44 24 2C 00 00 00 00 33 D2 48 89 B4 24 ?? ?? ?? ?? 41 B8";
// マップ: カーソルが画面端を越えた分（xmm10、xmm9）だけ地図をスクロールするかの判定
constexpr std::string_view MapScroll = "41 0F 28 C2 41 0F 54 C5 41 0F 2F C6 73 ?? 41 0F 28 C1 41 0F 54 C5 41 0F 2F C6 73 ?? F3 0F 10 44 24 ?? 41 0F 54 C5";
// マップ: 地図を開くとき、アイコンの種類（r8 + r12 が種類のデータ）ごとに全体マップに出すかを見て表示枠を作る箇所（14 バイト目が表示するかのメンバーの位置）
constexpr std::string_view MapIconPaneInit = "49 3B D5 0F 86 ?? ?? ?? ?? 43 80 7C 04 13 00 0F 84";
// マップ: 地域（r15）の配置物の一覧から地点のアイコンを登録する処理で、一覧ごとの登録を始める箇所（28 バイト目が登録関数の引数を置くスタックの位置、42 バイト目が登録関数の呼び出し）
constexpr std::string_view MapIconAreaLists = "4C 8D 7F 10 49 8B 9F ?? ?? ?? ?? 49 8B B7 ?? ?? ?? ?? 48 3B DE 74 ?? 4C 8B 7C 24 ?? 90 4D 8B CF 4D 8B C6 48 8B 13 49 8B CD E8";
// マップ: 配置物から地点を求める箇所（2 バイト目が地点の部品の種類、6 バイト目が部品を探す関数の呼び出し、23 バイト目が地点の ID の位置、39 バイト目が地点の一覧、43 バイト目が地点を探す関数の呼び出し、60 バイト目が地点のアイコンの名前の位置）
constexpr std::string_view MapIconLocation = "B2 08 49 8B CE E8 ?? ?? ?? ?? 48 85 C0 0F 84 ?? ?? ?? ?? 48 8B 70 ?? 48 85 F6 0F 84 ?? ?? ?? ?? 48 8B D6 48 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 85 C0 0F 84 ?? ?? ?? ?? 4C 8D 60 ??";
// マップ: アイコンの名前から種類のデータを求める箇所（7 バイト目がアイコンの種類の一覧、11 バイト目が種類のデータを探す関数の呼び出し）
constexpr std::string_view MapIconData = "49 8B D4 48 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 4C 8B F8 48 85 C0 0F 84 ?? ?? ?? ?? 80 78 ?? 00 0F 84";
// マップ: 地図を最も縮小したとき、種類の番号（eax）がクエストからランドマーク（小）までのアイコンを隠す判定（4 バイト目がアイコンを持つメンバーの位置、5 バイト目がアイコンの名前を返す関数の呼び出し、23 バイト目から判定）
constexpr std::string_view MapIconFarZoom = "48 8B 4B 10 E8 ?? ?? ?? ?? 48 8B C8 E8 ?? ?? ?? ?? 83 F8 2A 77 ?? 83 C0 E4 83 F8 0A 77";
// マップ: 地図の拡大率の目標を下限（xmm0、rbx がマップ画面）以上に収める箇所
constexpr std::string_view MapZoomClamp = "F3 0F 58 C8 F3 0F 11 8B ?? ?? ?? ?? F3 0F 10 8B ?? ?? ?? ?? F3 0F 10 83 ?? ?? ?? ?? 0F 2F C8 73 ?? F3 0F 10 83 ?? ?? ?? ?? F3 0F 5F C1";
// マップ: 地図の大きさと表示範囲から拡大率の下限を求める箇所（5、32 バイト目が地図の幅と高さ、40、60 バイト目が表示範囲の幅と高さの半分のメンバーの位置、48 バイト目が地図の表示に掛ける係数）
constexpr std::string_view MapZoomSize = "F3 0F 11 ?? ?? ?? ?? ?? 0F 28 C5 66 0F 6E 60 ?? 0F 5B E4 F3 0F 59 25 ?? ?? ?? ?? F3 0F 11 ?? ?? ?? ?? ?? F3 0F 10 ?? ?? ?? ?? ?? F3 0F 10 1D ?? ?? ?? ?? F3 0F 58 FF F3 0F 10";
// 右スティックの入力を返す関数の呼び出し（マップでは使われていないため、他の画面の処理から呼び出し先を求める）
constexpr std::string_view RightStick = "41 B9 ?? ?? ?? ?? 48 89 7C 24 20 4C 8D 45 77 48 8B C8 48 8D 55 67 E8";
// ハウジング: キャラクターの速度をエリア内に収める関数で、エリアの範囲を取得する箇所（2 つ目の呼び出しが返す rax がエリアの範囲で、0 なら制限しない）
constexpr std::string_view HousingMoveClamp = "E8 ?? ?? ?? ?? 48 85 C0 0F 84 ?? ?? ?? ?? 48 8B C8 E8 ?? ?? ?? ?? 48 8B D8 48 85 C0 0F 84 ?? ?? ?? ?? 49 8B 4F 08 0F 28 D6 F3 0F 59 91 E8 00 00 00";
// ハウジング: 編集画面の家具の一覧で、家具を置けるエリアのビットを求めて今のエリアのビットと比べる箇所（10 バイト目が呼び出し）
constexpr std::string_view HousingBaseTypeList = "48 8B 0B 8B 89 1C 01 00 00 E8 ?? ?? ?? ?? 48 8B 0B 66 41 85 C4 0F 95 C2 E8";
// ハウジング: 家具のデータから置けるエリアのビットを求めて記録する箇所（先頭が呼び出し）
constexpr std::string_view HousingBaseTypeData = "E8 ?? ?? ?? ?? 44 0F B7 F8 66 89 45 B0 49 8B CE E8";
// ハウジング: 設置する家具の種類を求める箇所（4 バイト目が設置する家具を持つメンバーの位置、8 バイト目が種類を返す関数の呼び出し）
constexpr std::string_view HousingObjectCategory = "48 8B 8F ?? ?? ?? ?? E8 ?? ?? ?? ?? 83 F8 0D 0F 87";
// ハウジング: 家具の種類ごとの設置数（ecx）が上限（esi）を超えていれば、設置できない理由をモジュールの上限にする箇所
constexpr std::string_view HousingModuleLimit = "3B CE 7E ?? C7 87 ?? ?? ?? ?? 0E 00 00 00";
// 操作中のキャラクターを返す関数の冒頭（キャラクターの種類を確かめてから返す）
constexpr std::string_view PlayerCharacter = "40 53 48 83 EC 20 48 8B 1D ?? ?? ?? ?? 48 85 DB 74 30 48 8B 5B 30 48 85 DB 74 27 48 8B 03 48 8B CB FF 50 08 48 83 38 00 74 18 81 78 0C 0D 01 92 A2 75 0F 83 78 08 0A";
// 写真モード: キャラクターのモデルを取得し、表示または非表示にする箇所（モデルの取得、表示、非表示の呼び出しを含む）
constexpr std::string_view PhotoCharacterVisible = "48 8B 8B E8 00 00 00 48 85 C9 74 1E E8 ?? ?? ?? ?? 48 85 C0 74 14 48 8B C8 40 84 FF 74 07 E8 ?? ?? ?? ?? EB 05 E8";
// キャラクターの移動処理で、移動後の位置をキャラクターに設定する直前
constexpr std::string_view CharacterMove = "48 8B 8B A0 00 00 00 48 8D 54 24 40 E8 ?? ?? ?? ?? 48 8B 8B 00 01 00 00 48 8B 01 FF 50 08 83 F8 06";
// ショップ: トレード後のセリフを決定ボタンで閉じるかの判定で、入力を判定する機器の指定（[rsp+0x20]）に 0 を書き込む箇所
constexpr std::string_view TradeTalkDecide = "C7 44 24 20 00 00 00 00 41 B8 ?? ?? ?? ?? 48 8D 15 ?? ?? ?? ?? 48 8B C8 E8 ?? ?? ?? ?? 84 C0 74 ?? 33 D2 48 8B CB E8 ?? ?? ?? ?? 33 C0";
// 描画: 周辺減光の値（rbx+0xE0 から 3 つ、3 つ目が大きいほど周囲が暗くならない）をシェーダーの定数へ書き込む箇所
constexpr std::string_view LimbDarkening = "49 8B D2 48 83 F8 0C 75 1F F2 0F 10 83 E0 00 00 00 F2 41 0F 11 41 10 8B 83 E8 00 00 00";
// 一時メモリのブロックを確保し直す関数の冒頭（rcx がアロケーター、rdx が古いブロック、r8 が大きさ）
constexpr std::string_view PoolReallocEntry = "4C 89 44 24 18 48 89 54 24 10 55 41 56 48 83 EC 48 4D 8B F0 48 8B E9 4C 3B 41 18 76 0A";
// 一時メモリのブロックを解放する関数の冒頭（rdx が解放するブロック）
constexpr std::string_view PoolFree = "48 83 EC 28 48 85 D2 74 ?? 48 8B 41 18 48 89 5C 24 30 48 89 74 24 38 48 89 7C 24 20 48 8D 79 30 8B 34 02";
// 一時メモリのブロックを確保し直す関数で、古いブロックの内容を新しいブロックへコピーした直後（rsi が新しいブロック、rbp がアロケーター）
constexpr std::string_view PoolRealloc = "48 85 C0 74 0E 4D 8B C6 48 8B D0 48 8B CE E8 ?? ?? ?? ?? 48 8B C6 48 8B 74 24 40 48 83 C4 48 41 5E 5D C3";
}  // namespace Patterns
