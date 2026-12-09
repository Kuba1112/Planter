/**
 * @file graphics.h
 * @brief Flash-resident 5x8 ASCII font and 64x64 OLED icon bitmaps.
 */

#ifndef PLANTER_UI_GRAPHICS_H_
#define PLANTER_UI_GRAPHICS_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

extern const uint8_t Font5x8[96][5];
extern const uint8_t BigCat_Bitmap[];
extern const uint8_t Sunflower_Bitmap[];
extern const uint8_t WaterPump_Bitmap[];
extern const uint8_t WaterDrop_Bitmap[];
extern const uint8_t Battery_Bitmap[];

#ifdef __cplusplus
}
#endif

#endif /* PLANTER_UI_GRAPHICS_H_ */
