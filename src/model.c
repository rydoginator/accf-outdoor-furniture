/* Outdoor furniture unity entry point.
 * Subsystems share the cache and native hooks; keep this order.
 * src/build.py flattens these fragments before regional relocation.
 * Do not compile the .inc fragments independently. */
#include "model/model_core.inc"
#include "model/model_placement.inc"
#include "model/model_cache.inc"
#include "model/model_pointer.inc"
#include "model/model_motion.inc"
#include "model/model_music.inc"
#include "model/model_sound.inc"
#include "model/model_seating.inc"
#include "model/model_interaction.inc"
#include "model/model_tv_material.inc"
#include "model/model_gyroid.inc"
#include "model/model_tv.inc"
#include "model/model_cleanup.inc"
#include "model/model_lighting.inc"
#include "model/model_render.inc"
