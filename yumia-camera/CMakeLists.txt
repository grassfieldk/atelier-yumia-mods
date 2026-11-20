add_library(YumiaCamera SHARED
    src/dllmain.cpp src/common.cpp src/field.cpp src/battle.cpp src/photo.cpp src/map.cpp src/housing.cpp src/shop.cpp src/graphics.cpp src/pool.cpp
    src/proxy.cpp src/exports.def)
target_compile_features(YumiaCamera PRIVATE cxx_std_23)
target_compile_options(YumiaCamera PRIVATE /utf-8 /W4)
target_compile_definitions(YumiaCamera PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(YumiaCamera PRIVATE safetyhook::safetyhook)
