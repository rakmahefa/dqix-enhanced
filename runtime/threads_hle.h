#pragma once

#include "nds.h"
#include "dispatch.h"

/* Native Nitro SDK thread/context replacements also used by the Android
 * launcher's empty generated dispatch table. */
const RecompFunc* threads_hle_find(Core* k, uint32_t addr);
