include(FetchContent)

set(SAFETYHOOK_FETCH_ZYDIS ON CACHE BOOL "" FORCE)
FetchContent_Declare(safetyhook
    GIT_REPOSITORY https://github.com/cursey/safetyhook.git
    GIT_TAG c3f3f306a0f12d1811c0b713ad2ed2a8ddc6cf55
)
FetchContent_MakeAvailable(safetyhook)
