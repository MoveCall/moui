#include "moui_drv_ssd1608.h"
#include <stdlib.h>
#include <string.h>

/* SSD1608 30-byte full refresh waveform LUT (Full Refresh) */
static const uint8_t s_lut_full[30] = {
    0x02, 0x02, 0x01, 0x11, 0x12, 0x12, 0x22, 0x22,
    0x66, 0x69, 0x69, 0x59, 0x58, 0x99, 0x99, 0x88,
    0x00, 0x00, 0x00, 0x00, 0xF8, 0xB4, 0x13, 0x51,
    0x35, 0x51, 0x51, 0x19, 0x01, 0x00
};

/* SSD1608 30-byte fast partial refresh waveform LUT (Partial Refresh, ~0.3s) */
static const uint8_t s_lut_partial[30] = {
    0x10, 0x18, 0x18, 0x08, 0x18, 0x18, 0x08, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x13, 0x14, 0x44, 0x12,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

static inline void ssd1608_cmd(moui_drv_ssd1608_t *drv, uint8_t cmd)
{
    drv->cfg.write_cmd(cmd, drv->cfg.user);
}

static inline void ssd1608_data(moui_drv_ssd1608_t *drv, const uint8_t *data, uint32_t len)
{
    drv->cfg.write_data(data, len, drv->cfg.user);
}

static inline void ssd1608_byte(moui_drv_ssd1608_t *drv, uint8_t val)
{
    if (drv->cfg.write_data_byte) {
        drv->cfg.write_data_byte(val, drv->cfg.user);
    } else {
        drv->cfg.write_data(&val, 1, drv->cfg.user);
    }
}

static void ssd1608_load_lut(moui_drv_ssd1608_t *drv, bool partial)
{
    ssd1608_cmd(drv, 0x32); /* Write LUT Register */
    ssd1608_data(drv, partial ? s_lut_partial : s_lut_full, 30);
    drv->current_mode = partial ? 1 : 0;
}

static void ssd1608_init_registers(moui_drv_ssd1608_t *drv, bool partial)
{
    const int h = drv->cfg.height;

    if (drv->cfg.hw_reset) {
        drv->cfg.hw_reset(drv->cfg.user);
    }

    /* 1. Driver Output Control */
    ssd1608_cmd(drv, 0x01);
    ssd1608_byte(drv, (uint8_t)((h - 1) & 0xFF));
    ssd1608_byte(drv, (uint8_t)(((h - 1) >> 8) & 0xFF));
    ssd1608_byte(drv, 0x00);

    /* 2. Booster Soft Start Control */
    ssd1608_cmd(drv, 0x0C);
    ssd1608_byte(drv, 0xD7);
    ssd1608_byte(drv, 0xD6);
    ssd1608_byte(drv, 0x9D);

    /* 3. VCOM Setting */
    ssd1608_cmd(drv, 0x2C);
    ssd1608_byte(drv, 0xA8);

    /* 4. Set Dummy Line Period */
    ssd1608_cmd(drv, 0x3A);
    ssd1608_byte(drv, 0x1A);

    /* 5. Set Gate Line Width */
    ssd1608_cmd(drv, 0x3B);
    ssd1608_byte(drv, 0x08);

    /* 6. Data Entry Mode: X increment, Y increment */
    ssd1608_cmd(drv, 0x11);
    ssd1608_byte(drv, 0x03);

    /* 7. Load Waveform LUT */
    ssd1608_load_lut(drv, partial);
}

static void ssd1608_set_window(moui_drv_ssd1608_t *drv, uint16_t xs, uint16_t ys, uint16_t xe, uint16_t ye)
{
    ssd1608_cmd(drv, 0x44); /* Set RAM X Start/End */
    ssd1608_byte(drv, (uint8_t)((xs >> 3) & 0xFF));
    ssd1608_byte(drv, (uint8_t)((xe >> 3) & 0xFF));

    ssd1608_cmd(drv, 0x45); /* Set RAM Y Start/End */
    ssd1608_byte(drv, (uint8_t)(ys & 0xFF));
    ssd1608_byte(drv, (uint8_t)((ys >> 8) & 0xFF));
    ssd1608_byte(drv, (uint8_t)(ye & 0xFF));
    ssd1608_byte(drv, (uint8_t)((ye >> 8) & 0xFF));
}

static void ssd1608_set_cursor(moui_drv_ssd1608_t *drv, uint16_t x, uint16_t y)
{
    ssd1608_cmd(drv, 0x4E); /* Set RAM X Address Counter */
    ssd1608_byte(drv, (uint8_t)((x >> 3) & 0xFF));

    ssd1608_cmd(drv, 0x4F); /* Set RAM Y Address Counter */
    ssd1608_byte(drv, (uint8_t)(y & 0xFF));
    ssd1608_byte(drv, (uint8_t)((y >> 8) & 0xFF));
}

static void ssd1608_hw_flush(const uint8_t *data, uint32_t len, void *user)
{
    (void)len;
    moui_drv_ssd1608_t *drv = (moui_drv_ssd1608_t *)user;
    const int w = drv->cfg.width;
    const int h = drv->cfg.height;
    const uint16_t row_bytes = (uint16_t)((w + 7) / 8);

    ssd1608_set_window(drv, 0, 0, (uint16_t)(w > 0 ? w - 1 : 0), (uint16_t)(h > 0 ? h - 1 : 0));

    for (uint16_t j = 0; j < (uint16_t)h; j++) {
        ssd1608_set_cursor(drv, 0, j);
        ssd1608_cmd(drv, 0x24); /* Write RAM (Black / White) */
        ssd1608_data(drv, &data[j * row_bytes], row_bytes);
    }

    /* Trigger Display Refresh */
    ssd1608_cmd(drv, 0x22);
    ssd1608_byte(drv, 0xC4);
    ssd1608_cmd(drv, 0x20); /* Master Activation */
    ssd1608_cmd(drv, 0xFF); /* NOP */

    if (drv->cfg.wait_busy) {
        drv->cfg.wait_busy(drv->cfg.user);
    }
}

int moui_drv_ssd1608_init(moui_drv_ssd1608_t *drv, const moui_ssd1608_cfg_t *cfg)
{
    if (!drv || !cfg || !cfg->write_cmd || !cfg->write_data) {
        return -1;
    }

    memset(drv, 0, sizeof(*drv));
    drv->cfg = *cfg;
    if (drv->cfg.width <= 0)  drv->cfg.width  = 200;
    if (drv->cfg.height <= 0) drv->cfg.height = 200;

    int ret = moui_backend_fb_init(&drv->fb_be,
                                   drv->cfg.width,
                                   drv->cfg.height,
                                   MOUI_PIXFMT_MONO_HMSB,
                                   ssd1608_hw_flush,
                                   drv);
    if (ret != 0) {
        return ret;
    }

    ssd1608_init_registers(drv, drv->cfg.fast_partial);
    return 0;
}

void moui_drv_ssd1608_deinit(moui_drv_ssd1608_t *drv)
{
    if (!drv) return;
    moui_backend_fb_deinit(&drv->fb_be);
}

void moui_drv_ssd1608_set_partial(moui_drv_ssd1608_t *drv, bool partial)
{
    if (!drv) return;
    if ((drv->current_mode == 1) != partial) {
        ssd1608_init_registers(drv, partial);
    }
}

void moui_drv_ssd1608_sleep(moui_drv_ssd1608_t *drv)
{
    if (!drv) return;
    ssd1608_cmd(drv, 0x10); /* Deep Sleep Mode */
    ssd1608_byte(drv, 0x01);
}

moui_backend_t *moui_drv_ssd1608_backend(moui_drv_ssd1608_t *drv)
{
    return drv ? &drv->fb_be.base : NULL;
}
