#ifndef MOUI_DRV_SSD1608_H
#define MOUI_DRV_SSD1608_H

#ifdef __cplusplus
extern "C" {
#endif

#include "../backend/moui_backend_fb.h"
#include <stdbool.h>
#include <stdint.h>

/**
 * @brief SSD1608 / IL3820 / GDEP015OC1 E-Paper hardware configuration
 */
typedef struct {
    /* Hardware operation callbacks */
    void (*write_cmd)(uint8_t cmd, void *user);
    void (*write_data)(const uint8_t *data, uint32_t len, void *user);
    void (*write_data_byte)(uint8_t byte, void *user);
    void (*wait_busy)(void *user);
    void (*hw_reset)(void *user);
    void *user;

    /* Screen resolution in pixels (default: 200x200) */
    int width;
    int height;

    /* Refresh mode (true: initialize with fast partial refresh LUT) */
    bool fast_partial;
} moui_ssd1608_cfg_t;

/**
 * @brief SSD1608 driver context
 */
typedef struct {
    moui_backend_fb_t  fb_be;
    moui_ssd1608_cfg_t cfg;
    uint8_t            current_mode; /* 0: Full, 1: Partial */
} moui_drv_ssd1608_t;

/**
 * @brief Initialize SSD1608 driver and create Framebuffer backend
 *
 * @param drv Driver instance
 * @param cfg Configuration parameters
 * @return int 0: success, <0: failure
 */
int  moui_drv_ssd1608_init(moui_drv_ssd1608_t *drv, const moui_ssd1608_cfg_t *cfg);

/**
 * @brief Deinitialize driver and release resources
 */
void moui_drv_ssd1608_deinit(moui_drv_ssd1608_t *drv);

/**
 * @brief Switch between full and fast partial refresh waveform LUT
 *
 * @param drv Driver instance
 * @param partial true: fast partial refresh (~0.3s), false: full refresh (anti-ghosting)
 */
void moui_drv_ssd1608_set_partial(moui_drv_ssd1608_t *drv, bool partial);

/**
 * @brief Enter deep sleep mode (< 1 uA power consumption)
 */
void moui_drv_ssd1608_sleep(moui_drv_ssd1608_t *drv);

/**
 * @brief Get bound Moui backend pointer
 */
moui_backend_t *moui_drv_ssd1608_backend(moui_drv_ssd1608_t *drv);

#ifdef __cplusplus
}
#endif

#endif /* MOUI_DRV_SSD1608_H */
