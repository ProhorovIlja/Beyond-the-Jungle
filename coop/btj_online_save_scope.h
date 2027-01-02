#ifndef BTJ_ONLINE_SAVE_SCOPE_H
#define BTJ_ONLINE_SAVE_SCOPE_H
/* Reuse the stock savestate directory binding; isolate host online PSTs
 * from solo PSTs. Guest cards/guest state remain owned by existing runtime. */
static char btj_solo_save_dir[512];

static int btj_online_save_scope_enter(void)
{
    char path[512];
    const char *dir;
    uint32_t bios, entry;
    int n;
    if (!btj_cp_room()) return 1; /* not an online lobby */
    if (btj_solo_save_dir[0]) return 1;
    dir = savestate_dir();
    if (!dir || !dir[0] || strlen(dir) >= sizeof(btj_solo_save_dir)) return 0;
    n = snprintf(path, sizeof(path), "%s/btj-online", dir);
    if (n < 0 || (size_t)n >= sizeof(path)) return 0;
    memcpy(btj_solo_save_dir, dir, strlen(dir) + 1);
    savestate_get_integrity(&bios, &entry);
    savestate_configure(path, bios, entry, NULL, 0);
    /* Stock configure preserves the root/token when bios_token is NULL.
     * It creates directories but returns void, so verify its result. */
    if (strcmp(savestate_dir(), path)) return 0;
#if defined(_WIN32)
    {
        DWORD a = GetFileAttributesA(path);
        if (a == INVALID_FILE_ATTRIBUTES || !(a & FILE_ATTRIBUTE_DIRECTORY)) return 0;
    }
#else
    {
        struct stat st;
        if (stat(path, &st) != 0 || !S_ISDIR(st.st_mode)) return 0;
    }
#endif
    printf("btj: online host savestates isolated\n");
    return 1;
}

static void btj_online_save_scope_leave(void)
{
    uint32_t bios, entry;
    if (!btj_solo_save_dir[0]) return;
    savestate_get_integrity(&bios, &entry);
    savestate_configure(btj_solo_save_dir, bios, entry, NULL, 0);
    btj_solo_save_dir[0] = '\0';
}
#endif
