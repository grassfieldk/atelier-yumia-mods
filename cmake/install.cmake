# mise の install / uninstall タスクから呼び出されるスクリプト
# cmake -DACTION=install|uninstall -DGAME_DIR=<ゲームフォルダ> -DLOADER=dinput8|asi -DDLL=<DLL> -DINI=<INI> -P install.cmake

if(GAME_DIR STREQUAL "")
    message(FATAL_ERROR "ゲームフォルダが指定されていません、mise.local.toml の [env] に YUMIA_DIR を設定してください")
endif()
if(NOT IS_DIRECTORY "${GAME_DIR}")
    message(FATAL_ERROR "ゲームフォルダが見つかりません: ${GAME_DIR}")
endif()

if(LOADER STREQUAL "asi")
    set(dest "${GAME_DIR}/YumiaCamera.asi")
elseif(LOADER STREQUAL "dinput8")
    set(dest "${GAME_DIR}/dinput8.dll")
else()
    message(FATAL_ERROR "LOADER は dinput8 または asi を指定してください: ${LOADER}")
endif()

if(ACTION STREQUAL "uninstall")
    file(REMOVE "${dest}" "${GAME_DIR}/YumiaCamera.ini" "${GAME_DIR}/YumiaCamera.log")
    message(STATUS "削除しました: ${dest}")
    return()
endif()

# YumiaCamera.ini がない状態で dinput8.dll がある場合は他の Mod（ASI Loader など）のものとみなす
if(LOADER STREQUAL "dinput8" AND EXISTS "${dest}" AND NOT EXISTS "${GAME_DIR}/YumiaCamera.ini")
    message(FATAL_ERROR "他の dinput8.dll が存在します、ASI Loader を使用している場合は YUMIA_CAMERA_LOADER を asi にしてください")
endif()

file(COPY_FILE "${DLL}" "${dest}")
message(STATUS "インストールしました: ${dest}")

# 設定ファイルは利用者の変更を残すため、存在しない場合のみ配置する
if(NOT EXISTS "${GAME_DIR}/YumiaCamera.ini")
    file(COPY_FILE "${INI}" "${GAME_DIR}/YumiaCamera.ini")
endif()
