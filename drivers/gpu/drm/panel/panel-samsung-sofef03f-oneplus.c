// SPDX-License-Identifier: GPL-2.0-only
/*
 * Samsung SOFEF03F_M 1080x2400 90 Hz DSC command mode panel (OnePlus 7T).
 * UNTESTED bring-up driver. Command sequence taken from the 4.14 device tree.
 */

#include <linux/backlight.h>
#include <linux/delay.h>
#include <linux/gpio/consumer.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/regulator/consumer.h>

#include <drm/display/drm_dsc.h>
#include <drm/display/drm_dsc_helper.h>
#include <drm/drm_mipi_dsi.h>
#include <drm/drm_modes.h>
#include <drm/drm_panel.h>
#include <drm/drm_probe_helper.h>

struct sofef03f {
	struct drm_panel panel;
	struct mipi_dsi_device *dsi;
	struct drm_dsc_config dsc;
	struct regulator_bulk_data *supplies;
	struct gpio_desc *reset_gpio;
};

struct sofef03f_cmd {
	const u8 *data;
	size_t len;
	unsigned int delay_ms;
};

static const struct regulator_bulk_data sofef03f_supplies[] = {
	{ .supply = "vddio" },
	{ .supply = "avdd" },
};

static const u8 on_0[] = { 0x9d, 0x01 };
static const u8 on_1[] = { 0x9e, 0x11, 0x00, 0x00, 0x89, 0x30, 0x80, 0x09, 0x60, 0x04, 0x38, 0x00, 0x1e, 0x02, 0x1c, 0x02, 0x1c, 0x02, 0x00, 0x02, 0x0e, 0x00, 0x20, 0x02, 0xe3, 0x00, 0x07, 0x00, 0x0c, 0x03, 0x50, 0x03, 0x64, 0x18, 0x00, 0x10, 0xf0, 0x03, 0x0c, 0x20, 0x00, 0x06, 0x0b, 0x0b, 0x33, 0x0e, 0x1c, 0x2a, 0x38, 0x46, 0x54, 0x62, 0x69, 0x70, 0x77, 0x79, 0x7b, 0x7d, 0x7e, 0x01, 0x02, 0x01, 0x00, 0x09, 0x40, 0x09, 0xbe, 0x19, 0xfc, 0x19, 0xfa, 0x19, 0xf8, 0x1a, 0x38, 0x1a, 0x78, 0x1a, 0xb6, 0x2a, 0xf6, 0x2b, 0x34, 0x2b, 0x74, 0x3b, 0x74, 0x6b, 0xf4, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };
static const u8 on_2[] = { 0x11 };
static const u8 on_3[] = { 0xf0, 0x5a, 0x5a };
static const u8 on_4[] = { 0x35, 0x00 };
static const u8 on_5[] = { 0xf0, 0xa5, 0xa5 };
static const u8 on_6[] = { 0x2a, 0x00, 0x00, 0x04, 0x37 };
static const u8 on_7[] = { 0x2b, 0x00, 0x00, 0x09, 0x5f };
static const u8 on_8[] = { 0xf0, 0x5a, 0x5a };
static const u8 on_9[] = { 0xb0, 0x05 };
static const u8 on_10[] = { 0xb7, 0x13 };
static const u8 on_11[] = { 0xf0, 0xa5, 0xa5 };
static const u8 on_12[] = { 0xf0, 0x5a, 0x5a };
static const u8 on_13[] = { 0xb0, 0x01 };
static const u8 on_14[] = { 0xb7, 0x53 };
static const u8 on_15[] = { 0xf0, 0xa5, 0xa5 };
static const u8 on_16[] = { 0xf0, 0x5a, 0x5a };
static const u8 on_17[] = { 0xb0, 0x06 };
static const u8 on_18[] = { 0xb7, 0x01 };
static const u8 on_19[] = { 0xf0, 0xa5, 0xa5 };
static const u8 on_20[] = { 0xf0, 0x5a, 0x5a };
static const u8 on_21[] = { 0xdf, 0x83 };
static const u8 on_22[] = { 0xf0, 0xa5, 0xa5 };
static const u8 on_23[] = { 0xf0, 0x5a, 0x5a };
static const u8 on_24[] = { 0xb0, 0x0a };
static const u8 on_25[] = { 0xd5, 0x05 };
static const u8 on_26[] = { 0xf0, 0xa5, 0xa5 };
static const u8 on_27[] = { 0xf0, 0x5a, 0x5a };
static const u8 on_28[] = { 0xb0, 0x02 };
static const u8 on_29[] = { 0xec, 0x00, 0xc2, 0xc2, 0x42 };
static const u8 on_30[] = { 0xb0, 0x0d };
static const u8 on_31[] = { 0xec, 0x19 };
static const u8 on_32[] = { 0xf0, 0xa5, 0xa5 };
static const u8 on_33[] = { 0xfc, 0x5a, 0x5a };
static const u8 on_34[] = { 0xb0, 0x01 };
static const u8 on_35[] = { 0xe4, 0xa6, 0xc3, 0x42 };
static const u8 on_36[] = { 0xe9, 0x11, 0x75, 0xa6, 0xc3, 0x42, 0x96, 0x2f, 0x58, 0x96, 0x2f, 0x58, 0x00, 0x32, 0x32 };
static const u8 on_37[] = { 0xfc, 0xa5, 0xa5 };
static const u8 on_38[] = { 0x53, 0x20 };
static const u8 on_39[] = { 0xf0, 0x5a, 0x5a };
static const u8 on_40[] = { 0x60, 0x10 };
static const u8 on_41[] = { 0xf0, 0xa5, 0xa5 };
static const u8 on_42[] = { 0x29 };

static const struct sofef03f_cmd sofef03f_on[] = {
	{ on_0, sizeof(on_0), 0 },
	{ on_1, sizeof(on_1), 0 },
	{ on_2, sizeof(on_2), 10 },
	{ on_3, sizeof(on_3), 0 },
	{ on_4, sizeof(on_4), 0 },
	{ on_5, sizeof(on_5), 0 },
	{ on_6, sizeof(on_6), 0 },
	{ on_7, sizeof(on_7), 0 },
	{ on_8, sizeof(on_8), 0 },
	{ on_9, sizeof(on_9), 0 },
	{ on_10, sizeof(on_10), 0 },
	{ on_11, sizeof(on_11), 0 },
	{ on_12, sizeof(on_12), 0 },
	{ on_13, sizeof(on_13), 0 },
	{ on_14, sizeof(on_14), 0 },
	{ on_15, sizeof(on_15), 0 },
	{ on_16, sizeof(on_16), 0 },
	{ on_17, sizeof(on_17), 0 },
	{ on_18, sizeof(on_18), 0 },
	{ on_19, sizeof(on_19), 0 },
	{ on_20, sizeof(on_20), 0 },
	{ on_21, sizeof(on_21), 0 },
	{ on_22, sizeof(on_22), 0 },
	{ on_23, sizeof(on_23), 0 },
	{ on_24, sizeof(on_24), 0 },
	{ on_25, sizeof(on_25), 0 },
	{ on_26, sizeof(on_26), 0 },
	{ on_27, sizeof(on_27), 0 },
	{ on_28, sizeof(on_28), 0 },
	{ on_29, sizeof(on_29), 0 },
	{ on_30, sizeof(on_30), 0 },
	{ on_31, sizeof(on_31), 0 },
	{ on_32, sizeof(on_32), 0 },
	{ on_33, sizeof(on_33), 0 },
	{ on_34, sizeof(on_34), 0 },
	{ on_35, sizeof(on_35), 0 },
	{ on_36, sizeof(on_36), 0 },
	{ on_37, sizeof(on_37), 0 },
	{ on_38, sizeof(on_38), 0 },
	{ on_39, sizeof(on_39), 0 },
	{ on_40, sizeof(on_40), 0 },
	{ on_41, sizeof(on_41), 60 },
	{ on_42, sizeof(on_42), 0 },
};

static inline struct sofef03f *to_sofef03f(struct drm_panel *panel)
{
	return container_of(panel, struct sofef03f, panel);
}

static int sofef03f_prepare(struct drm_panel *panel)
{
	struct sofef03f *ctx = to_sofef03f(panel);
	struct mipi_dsi_multi_context dsi = { .dsi = ctx->dsi };
	int i, ret;

	ret = regulator_bulk_enable(ARRAY_SIZE(sofef03f_supplies), ctx->supplies);
	if (ret)
		return ret;
	msleep(25);

	gpiod_set_value_cansleep(ctx->reset_gpio, 0);
	usleep_range(10000, 11000);
	gpiod_set_value_cansleep(ctx->reset_gpio, 1);
	usleep_range(1000, 2000);
	gpiod_set_value_cansleep(ctx->reset_gpio, 0);
	usleep_range(10000, 11000);

	ctx->dsi->mode_flags |= MIPI_DSI_MODE_LPM;
	for (i = 0; i < ARRAY_SIZE(sofef03f_on); i++) {
		mipi_dsi_dcs_write_buffer_multi(&dsi, sofef03f_on[i].data,
						sofef03f_on[i].len);
		if (sofef03f_on[i].delay_ms)
			mipi_dsi_msleep(&dsi, sofef03f_on[i].delay_ms);
	}
	if (dsi.accum_err) {
		gpiod_set_value_cansleep(ctx->reset_gpio, 1);
		regulator_bulk_disable(ARRAY_SIZE(sofef03f_supplies), ctx->supplies);
	}

	return dsi.accum_err;
}

static int sofef03f_unprepare(struct drm_panel *panel)
{
	struct sofef03f *ctx = to_sofef03f(panel);
	struct mipi_dsi_multi_context dsi = { .dsi = ctx->dsi };

	mipi_dsi_dcs_set_display_off_multi(&dsi);
	mipi_dsi_msleep(&dsi, 20);
	mipi_dsi_dcs_enter_sleep_mode_multi(&dsi);
	mipi_dsi_msleep(&dsi, 100);
	gpiod_set_value_cansleep(ctx->reset_gpio, 1);
	regulator_bulk_disable(ARRAY_SIZE(sofef03f_supplies), ctx->supplies);

	return 0;
}

static const struct drm_display_mode sofef03f_mode = {
	.clock = (1080 + 52 + 24 + 24) * (2400 + 4 + 4 + 8) * 90 / 1000,
	.hdisplay = 1080,
	.hsync_start = 1080 + 52,
	.hsync_end = 1080 + 52 + 24,
	.htotal = 1080 + 52 + 24 + 24,
	.vdisplay = 2400,
	.vsync_start = 2400 + 4,
	.vsync_end = 2400 + 4 + 4,
	.vtotal = 2400 + 4 + 4 + 8,
	.width_mm = 68,
	.height_mm = 145,
	.type = DRM_MODE_TYPE_DRIVER | DRM_MODE_TYPE_PREFERRED,
};

static int sofef03f_get_modes(struct drm_panel *panel,
			      struct drm_connector *connector)
{
	return drm_connector_helper_get_modes_fixed(connector, &sofef03f_mode);
}

static const struct drm_panel_funcs sofef03f_funcs = {
	.prepare = sofef03f_prepare,
	.unprepare = sofef03f_unprepare,
	.get_modes = sofef03f_get_modes,
};

static int sofef03f_bl_update(struct backlight_device *bl)
{
	struct mipi_dsi_device *dsi = bl_get_data(bl);

	return mipi_dsi_dcs_set_display_brightness_large(dsi,
							 backlight_get_brightness(bl));
}

static const struct backlight_ops sofef03f_bl_ops = {
	.update_status = sofef03f_bl_update,
};

static int sofef03f_probe(struct mipi_dsi_device *dsi)
{
	const struct backlight_properties props = {
		.type = BACKLIGHT_RAW,
		.brightness = 400,
		.max_brightness = 1023,
	};
	struct device *dev = &dsi->dev;
	struct sofef03f *ctx;
	int ret;

	ctx = devm_drm_panel_alloc(dev, struct sofef03f, panel, &sofef03f_funcs,
				   DRM_MODE_CONNECTOR_DSI);
	if (IS_ERR(ctx))
		return PTR_ERR(ctx);

	ret = devm_regulator_bulk_get_const(dev, ARRAY_SIZE(sofef03f_supplies),
					    sofef03f_supplies, &ctx->supplies);
	if (ret)
		return dev_err_probe(dev, ret, "Failed to get regulators\n");

	ctx->reset_gpio = devm_gpiod_get(dev, "reset", GPIOD_OUT_LOW);
	if (IS_ERR(ctx->reset_gpio))
		return dev_err_probe(dev, PTR_ERR(ctx->reset_gpio),
				     "Failed to get reset gpio\n");

	ctx->dsi = dsi;
	mipi_dsi_set_drvdata(dsi, ctx);
	dsi->lanes = 4;
	dsi->format = MIPI_DSI_FMT_RGB888;
	dsi->mode_flags = MIPI_DSI_MODE_NO_EOT_PACKET |
			  MIPI_DSI_CLOCK_NON_CONTINUOUS | MIPI_DSI_MODE_LPM |
			  MIPI_DSI_MODE_DSC_ALL_SLICES_IN_PKT;
	ctx->panel.prepare_prev_first = true;

	ctx->dsc.dsc_version_major = 1;
	ctx->dsc.dsc_version_minor = 1;
	ctx->dsc.slice_height = 30;
	ctx->dsc.slice_width = 540;
	ctx->dsc.slice_count = 2;
	ctx->dsc.bits_per_component = 8;
	ctx->dsc.bits_per_pixel = 8 << 4;
	ctx->dsc.block_pred_enable = true;
	dsi->dsc = &ctx->dsc;

	ctx->panel.backlight = devm_backlight_device_register(dev, "panel0-backlight",
							      dev, dsi,
							      &sofef03f_bl_ops, &props);
	if (IS_ERR(ctx->panel.backlight))
		return dev_err_probe(dev, PTR_ERR(ctx->panel.backlight),
				     "Failed to create backlight\n");

	ret = devm_drm_panel_add(dev, &ctx->panel);
	if (ret)
		return ret;

	return devm_mipi_dsi_attach(dev, dsi);
}

static const struct of_device_id sofef03f_of_match[] = {
	{ .compatible = "samsung,sofef03f-m-oneplus-7t" },
	{ }
};
MODULE_DEVICE_TABLE(of, sofef03f_of_match);

static struct mipi_dsi_driver sofef03f_driver = {
	.probe = sofef03f_probe,
	.driver = {
		.name = "panel-samsung-sofef03f-oneplus",
		.of_match_table = sofef03f_of_match,
	},
};
module_mipi_dsi_driver(sofef03f_driver);

MODULE_DESCRIPTION("Samsung SOFEF03F_M DSC panel for the OnePlus 7T");
MODULE_LICENSE("GPL");
