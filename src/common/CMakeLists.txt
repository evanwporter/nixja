add_library(nixja-common STATIC common.cpp)

target_link_libraries(nixja-common PUBLIC
    PkgConfig::NIX_STORE
    nlohmann_json::nlohmann_json
    fmt::fmt
    spdlog::spdlog
    Boost::headers
)

target_include_directories(nixja-common PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

# target_precompile_headers(nixja-common PRIVATE
#     <nlohmann/json.hpp>
#     <nix/store/derivations.hh>
#     <nix/store/globals.hh>
#     <nix/store/store-api.hh>
#     <nix/store/store-dir-config.hh>
#     <nix/store/store-open.hh>
#     <nix/util/source-accessor.hh>
# )
