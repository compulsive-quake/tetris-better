#include "../include/tetris_better.h"
#ifndef REFUSE
static const TbApi *tb; static int frames;
static void frame(void) { if (++frames == 1) tb->log(tb, "first frame"); }
#ifndef PASSIVE /* for the real game: leaves the input alone */
static int wants(void) { return frames >= 3; }
#endif
#endif
TB_EXPORT const char *tb_mod_init(const TbApi *api, TbMod *mod) {
#ifdef REFUSE
    (void)api; (void)mod; return "Wrong game version";
#else
    tb = api; if (api->size < sizeof *api || mod->size < sizeof *mod || !api->mod_dir[0]) return "bad structures";
    mod->frame = frame;
#ifndef PASSIVE
    mod->wants_input = wants;
#endif
    return 0;
#endif
}
