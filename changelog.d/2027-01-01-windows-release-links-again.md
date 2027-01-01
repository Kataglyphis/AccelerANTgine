# Fixed (2027-01-01, the Windows release build links again)

- `lld-link` crashed on the Profile and Release builds since the update to toml++ 3.5.3. `Src/toml_config.cpp`, the one
  file that imports toml++, now compiles without LTO under clang-cl ([why](../docs/source/engineering_notes.md#llvm-tools)).
