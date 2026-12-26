# netplay_test

Paths in this page are relative to `tools/c`.

- `netplay_test`:
  the helpers of the former `tools/test_netplay_e2e.py` that the former `tools/test_netplay_match.py` imported too (both deleted after `ac79b0e`; free ports, `http_json` and `http_bytes` over WinHTTP, `spawn_mvc2dc` and `run_mvc2dc`, `without_played_at`,
  `make_synthetic_ko_replay`) and `forged_packets`.
  `np_game_patch` is the one patch of a run folder of `mvc2_test`, and `np_no_verdict` says whether a game was not started or did not end in time: with `--game` the tests then exit with 2.
  The game starts minimized without activation (`SW_SHOWMINNOACTIVE`), the server with `CREATE_NO_WINDOW`.
  `mvc2tools` links `winhttp` and `ws2_32` for it.
