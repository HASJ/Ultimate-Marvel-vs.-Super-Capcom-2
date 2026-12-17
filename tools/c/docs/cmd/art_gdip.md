# art_gdip

Paths in this page are relative to `tools/c`.

- `art_gdip`: the two art programs on Windows GDI+ (`gdiplus`, linked in `CMakeLists.txt`), the C ports of the former `tools/dm0c_netplay_art.ps1` and `tools/sel_label_art.ps1` (both deleted after `8441df9`): `dm0c_netplay_art` (`art_gdip_dm0c_netplay`) and `sel_label_art` (`art_gdip_sel_label`).
  Each System.Drawing call of the former scripts goes to the flat GDI+ function .NET calls, with .NET's arguments; GDI+ starts as .NET 11 starts it (`GdiplusStartupInputEx`, version 2).
  The programs are `dm0c_netplay_art [--disc-dir DIR] [--preview FILE] [--root DIR] [--out FILE]` and `sel_label_art [--preview FILE] [--root DIR] [--out FILE] [--header FILE]`; their files are equal, byte for byte, to what the former scripts wrote with pwsh 7.7 on .NET 11.
  `tests/test_art.c` compares them with the tracked files and skips without Arial or the disc files.
