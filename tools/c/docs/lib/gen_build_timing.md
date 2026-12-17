# gen_build_timing

Paths in this page are relative to `tools/c`.

- `gen_build_timing`: the timing half of `tools/gen_movelists.py` (`disp_name` through `fill_timing`, lines 211 to 1326) in `lib/gen_build_timing.c` and `gen_build_timing2.c`, with `gen_build_timing.h` the interface the rows half calls.
  It holds:
  - the code readers (`init_step_of`, `flash_call_of`, `end_entered_of`, `effect_steps_of`, `spawn_hint_for`, `shot_hit_of`, `shot_atck_no_of`);
  - `busy_timer`, `loops` and their checks, `super_freeze_ticks`, the hit-row readers and `routine_run_of`;
  - Rule A and Rule B of the advantage (`leave_kind`, `stop_gain_rule`, `run_timed_advantage`);
  - `fill_timing`.

  Equal to the Python on the replay of every `fill_timing` call of the generator's page build (59 characters, 2,199 calls, the whole row after each call and the log lines it adds).
  The routine runs use the full hooks (core, float, effects).
