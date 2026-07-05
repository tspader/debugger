#ifndef UI_H
#define UI_H

#include "dbg.h"
#include "clay.h"

#define UI_FONT_UI      0
#define UI_FONT_CODE    1
#define UI_FONT_UI_BOLD 2
#define UI_NUM_FONTS    3

Clay_RenderCommandArray ui_build(dbg_t* dbg, sp_mem_t frame);

#endif
