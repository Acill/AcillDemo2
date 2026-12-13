#ifndef DEMO_ASSETS_H
#define DEMO_ASSETS_H

#include <exec/types.h>

#define LOGO_W         256
#define LOGO_H         128
#define LOGO_PLANES    4
#define LOGO_ROW_BYTES 32
#define LOGO_FRAMES    24
#define LOGO_PLANE_SZ  (LOGO_ROW_BYTES * LOGO_H)
#define LOGO_FRAME_SZ  (LOGO_PLANE_SZ * LOGO_PLANES)
#define LOGO_ALL_SZ    393216
#define LOGO_MASK_SZ   98304

#define CUBE_W         160
#define CUBE_H         72
#define CUBE_PLANES    4
#define CUBE_ROW_BYTES 20
#define CUBE_FRAMES    24
#define CUBE_PLANE_SZ  (CUBE_ROW_BYTES * CUBE_H)
#define CUBE_FRAME_SZ  (CUBE_PLANE_SZ * CUBE_PLANES)
#define CUBE_ALL_SZ    138240
#define CUBE_MASK_SZ   34560

#define SPHERE_W         160
#define SPHERE_H         80
#define SPHERE_PLANES    4
#define SPHERE_ROW_BYTES 20
#define SPHERE_FRAMES    24
#define SPHERE_PLANE_SZ  (SPHERE_ROW_BYTES * SPHERE_H)
#define SPHERE_FRAME_SZ  (SPHERE_PLANE_SZ * SPHERE_PLANES)
#define SPHERE_ALL_SZ    153600
#define SPHERE_MASK_SZ   38400

#define FLOOR_W         640
#define FLOOR_H         50
#define FLOOR_PHASES    16
#define FLOOR_ROW_BYTES 80
#define FLOOR_PHASE_SZ  (FLOOR_ROW_BYTES * FLOOR_H)
#define FLOOR_ALL_SZ    64000

#define SPR_W         64
#define SPR_H         24
#define SPR_PLANES    4
#define SPR_ROW_BYTES 8
#define SPR_FRAMES    4
#define SPR_CONSOLES  5
#define SPR_PLANE_SZ  (SPR_ROW_BYTES * SPR_H)
#define SPR_FRAME_SZ  (SPR_PLANE_SZ * SPR_PLANES)
#define SPR_ALL_SZ    15360
#define SPR_MASK_SZ   3840

extern const UWORD master_palette[16];
extern const UBYTE logo_frames_data[LOGO_ALL_SZ];
extern const UBYTE logo_masks_data[LOGO_MASK_SZ];
extern const UBYTE cube_frames_data[CUBE_ALL_SZ];
extern const UBYTE cube_masks_data[CUBE_MASK_SZ];
extern const UBYTE sphere_frames_data[SPHERE_ALL_SZ];
extern const UBYTE sphere_masks_data[SPHERE_MASK_SZ];
extern const UBYTE floor_phases_data[FLOOR_ALL_SZ];
extern const UBYTE parade_frames_data[SPR_ALL_SZ];
extern const UBYTE parade_masks_data[SPR_MASK_SZ];

#endif
