/* The fields of app_sound.c, inside struct App (app.h): the sound's name beside "se:", its rename window and Play. The
 * const char * paths belong to the Tkc; var_sound_name and var_sound_new are made by app_vars_init. */

    const char *var_sound_name; /* "voice 12: Hadouken (?)" */
    const char *var_sound_new;  /* the rename window's entry */
    const char *sound_label, *sound_play_btn, *sound_rename_btn;
    const char *sound_win, *sound_entry; /* the rename window; NULL while closed */
    int sound_win_file, sound_win_no;    /* the sound it renames: the names file (a character, or SOUND_NAMES_EFFECTS) */
    char *sound_dir;                     /* NULL: SOUND_NAMES_DIR under repo_root; owned */
    AppSoundTable sound_voices, sound_effects; /* the names files as last read */
    AppSoundBank voice_bank, effect_bank;      /* the disc's banks as last read, for "plays nothing" */
    bool sound_play_muted;                     /* the tests: Play makes the sound and hands nothing to Windows */
    size_t sound_played_frames;                /* the length of the last sound made */
