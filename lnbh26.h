/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 *
 * Driver for LNB supply and control IC STMicroelectronics LNBH26
 *
 * Copyright (C) 2026 Alexey A. Tugeev <alx.tugeev@gmail.com>
 */

#ifndef LNBH26_H
#define LNBH26_H

#include <linux/i2c.h>
#include <linux/dvb/frontend.h>

#define LNBH26_CH_A 0
#define LNBH26_CH_B 1

/* Output voltage selection */
#define LNBH26_CFG1_CH_VOUT_OFF(ch) (0 << (4 * (ch)))
#define LNBH26_CFG1_CH_VOUT_13_000(ch) (1 << (4 * (ch)))
#define LNBH26_CFG1_CH_VOUT_13_333(ch) (2 << (4 * (ch)))
#define LNBH26_CFG1_CH_VOUT_13_667(ch) (3 << (4 * (ch)))
#define LNBH26_CFG1_CH_VOUT_14_000(ch) (4 << (4 * (ch)))
#define LNBH26_CFG1_CH_VOUT_14_333(ch) (5 << (4 * (ch)))
#define LNBH26_CFG1_CH_VOUT_14_667(ch) (6 << (4 * (ch)))
#define LNBH26_CFG1_CH_VOUT_15_000(ch) (7 << (4 * (ch)))
#define LNBH26_CFG1_CH_VOUT_18_150(ch) (8 << (4 * (ch)))
#define LNBH26_CFG1_CH_VOUT_18_483(ch) (9 << (4 * (ch)))
#define LNBH26_CFG1_CH_VOUT_18_817(ch) (10 << (4 * (ch)))
#define LNBH26_CFG1_CH_VOUT_19_150(ch) (11 << (4 * (ch)))
#define LNBH26_CFG1_CH_VOUT_19_483(ch) (12 << (4 * (ch)))
#define LNBH26_CFG1_CH_VOUT_19_817(ch) (13 << (4 * (ch)))
#define LNBH26_CFG1_CH_VOUT_20_150(ch) (14 << (4 * (ch)))
#define LNBH26_CFG1_CH_VOUT_20_483(ch) (15 << (4 * (ch)))

/* 22 kHz tone enabled. Tone output controlled by DSQIN pin */
#define LNBH26_CFG2_CH_TEN(ch) (BIT(0) << (4 * (ch)))
/* Low power mode activated (used only with 22 kHz tone output disabled) */
#define LNBH26_CFG2_CH_LPM(ch) (BIT(1) << (4 * (ch)))
/* DSQIN input pin is set to receive external: 22 kHz TTL signal source(bit set)/DiSEqC envelope TTL signal(bit uset)  */
#define LNBH26_CFG2_CH_EXTM(ch) (BIT(2) << (4 * (ch)))

/* Current limit of LNB output (Vout pin) set to lower(bit set) / default(bit unset)  current range */
#define LNBH26_CFG3_CH_ISET(ch) (BIT(0) << (4 * (ch)))
/* DC-DC, inductor switching current limit set to 2.5A(bit set)/4A(bit unset) */
#define LNBH26_CFG3_CH_ISW(ch) (BIT(1) << (4 * (ch)))
/* Pulsed (Dynamic) LNB output current limiting is deactivated */
#define LNBH26_CFG3_CH_PCL(ch) (BIT(2) << (4 * (ch)))
/* Pulsed (Dynamic) LNB output current TON time set to 180(bit set)/90(bit unset) ms typ */
#define LNBH26_CFG3_CH_TIMER(ch) (BIT(3) << (4 * (ch)))

/* IMON diagnostic function is enabled. (VOUT is set to 21 V typ. */
#define LNBH26_CFG4_EN_IMON(ch) (BIT(0) << (4 * (ch)))
/* LNB output behavior after overload protection. See  datashet */
#define LNBH26_CFG4_OLR BIT(3)
/* LNB output behavior after thermal protection. See  datashet */
#define LNBH26_CFG4_THERM BIT(6)
/* DC-DC converter compensation set to use HIGH(bit set)/LOW(bit unset) E.S.R. capacitors (VUP pin) */
#define LNBH26_CFG4_COMP BIT(6)

struct lnbh26_device {
	struct i2c_adapter *i2c;
	u8 i2c_address;
	struct mutex lock;
	u8 config_cache[4];
};

struct lnbh26_config {
	struct lnbh26_device *dev;
	u8 chan;
	u8 data_config[4];
};

#if IS_REACHABLE(CONFIG_DVB_LNBH26)
struct dvb_frontend *lnbh26_attach(struct dvb_frontend *fe,
				   struct lnbh26_device *core,
				   struct lnbh26_config *cfg);

struct lnbh26_device *lnbh26_device_alloc(struct device *dev,
					  struct i2c_adapter *i2c,
					  u8 i2c_address, u8 common_cfg);
#else
static inline struct dvb_frontend *lnbh26_attach(struct dvb_frontend *fe,
						 struct lnbh26_device *core,
						 struct lnbh26_config *cfg)
{
	printk(KERN_WARNING "%s: driver disabled by Kconfig\n", __func__);
	return NULL;
}

static struct lnbh26_device *lnbh26_device_alloc(struct device *dev,
						 struct i2c_adapter *i2c,
						 u8 i2c_address, u8 common_cfg)
{
	printk(KERN_WARNING "%s: driver disabled by Kconfig\n", __func__);
	return NULL;
}

#endif

#endif
