// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * lnbh26.c
 *
 * Driver for LNB supply and control IC LNBH26
 * 
 * Copyright (C) 2026 Alexey A. Tugeev <alx.tugeev@gmail.com>
 *
*/

#include <media/dvb_frontend.h>
#include "lnbh26.h"

/**
 * struct lnbh26_priv - LNBH26 driver private data
 * @core:       pointer to the chip device core data
 * @ch : 		channel attached to curent frontend
 */
struct lnbh26_priv {
	struct lnbh26_device *core;
	u8 ch;
};

#define LNBH26_STATUS1_CH_OLF(ch) BIT(0 + (ch))
#define LNBH26_STATUS1_CH_VMON(ch) BIT(2 + (ch))
#define LNBH26_STATUS1_CH_PDO(ch) BIT(4 + (ch))
#define LNBH26_STATUS1_OTF BIT(6)
#define LNBH26_STATUS1_PNG BIT(7)

#define LNBH26_STATUS2_CH_TDET(ch) BIT(0 + (ch))
#define LNBH26_STATUS2_TMON(ch) BIT(2 + (ch))
#define LNBH26_STATUS2_IMON(ch) BIT(4 + (ch))

#define VSEL_MSK(ch) GENMASK((ch) * 4 + 3, (ch) * 4)
#define CFG2_MSK(ch)                                       \
	(LNBH26_CFG2_CH_TEN(ch) | LNBH26_CFG2_CH_LPM(ch) | \
	 LNBH26_CFG2_CH_EXTM(ch))
#define CFG3_MSK(ch)                                        \
	(LNBH26_CFG3_CH_ISET(ch) | LNBH26_CFG3_CH_ISW(ch) | \
	 LNBH26_CFG3_CH_PCL(ch) | LNBH26_CFG3_CH_TIMER(ch))
#define CFG4_MSK(ch) (LNBH26_CFG4_EN_IMON(ch))

#define UPDATE_CORE_CACHE(idx, msk, val)                           \
	do {                                                       \
		priv->core->config_cache[idx] =                    \
			(priv->core->config_cache[idx] & ~(msk)) | \
			((val) & (msk));                           \
	} while (0)

static int lnbh26_read_vmon(struct lnbh26_priv *priv)
{
	int i, ret;
	u8 addr = 0x00;
	u8 status[6];

	struct i2c_msg msg[2] = { { .addr = priv->core->i2c_address,
				    .flags = 0,
				    .len = 1,
				    .buf = &addr },
				  { .addr = priv->core->i2c_address,
				    .flags = I2C_M_RD,
				    .len = sizeof(status),
				    .buf = status } };

	for (i = 0; i < 2; i++) {
		ret = i2c_transfer(priv->core->i2c, &msg[i], 1);
		if (ret >= 0 && ret != 1)
			ret = -EIO;
		if (ret < 0) {
			dev_dbg(&priv->core->i2c->dev,
				"%s(): I2C transfer %d failed (%d)\n", __func__,
				i, ret);
			return ret;
		}
	}

	mutex_lock(&priv->core->lock);
	memcpy(priv->core->config_cache, &status[2],
	       sizeof(priv->core->config_cache));
	mutex_unlock(&priv->core->lock);

	dev_dbg(&priv->core->i2c->dev, "%s(): %*ph\n", __func__,
		(int)sizeof(status), status);
	if ((status[0] &
	     (LNBH26_STATUS1_CH_OLF(priv->ch) |
	      LNBH26_STATUS1_CH_VMON(priv->ch) |
	      LNBH26_STATUS1_CH_PDO(priv->ch) | LNBH26_STATUS1_OTF)) != 0) {
		dev_err(&priv->core->i2c->dev,
			"%s(): voltage in failure state, status reg 0x%x\n",
			__func__, status[0]);
		return -EIO;
	}
	return 0;
}

static int lnbh26_update_registers(struct dvb_frontend *fe)
{
	u8 data[5];
	struct lnbh26_priv *priv = fe->sec_priv;
	struct i2c_msg msg = { .addr = priv->core->i2c_address,
			       .flags = 0,
			       .len = sizeof(data),
			       .buf = data };
	int ret;

	data[0] = 0x2;
	memcpy(&data[1], priv->core->config_cache,
	       sizeof(priv->core->config_cache));
	ret = i2c_transfer(priv->core->i2c, &msg, 1);

	dev_dbg(&priv->core->i2c->dev,
		"%s(): I2C 0x%x write [ %02x %02x %02x %02x ]\n", __func__,
		priv->core->i2c_address, data[1], data[2], data[3], data[4]);

	return ret;
}

static int lnbh26_set_tone(struct dvb_frontend *fe, enum fe_sec_tone_mode tone)
{
	int ret;
	u8 tout;
	const char *tsel;
	struct lnbh26_priv *priv = fe->sec_priv;

	if (tone == SEC_TONE_ON) {
		tout = LNBH26_CFG2_CH_TEN(priv->ch);
		tsel = "22 kHz on";
	} else {
		tout = 0;
		tsel = "22 kHz off";
	}

	mutex_lock(&priv->core->lock);
	UPDATE_CORE_CACHE(1, LNBH26_CFG2_CH_TEN(priv->ch), tout);
	ret = lnbh26_update_registers(fe);
	mutex_unlock(&priv->core->lock);

	if (ret >= 0 && ret != 1)
		ret = -EIO;
	if (ret < 0) {
		dev_err(&priv->core->i2c->dev,
			"%s(): %s lnbh26 update registers error (%d)\n",
			__func__, tsel, ret);
		return ret;
	}
	if (tone != SEC_TONE_OFF) {
		msleep(120);
		ret = lnbh26_read_vmon(priv);
	} else {
		msleep(20);
		ret = 0;
	}
	return ret;
}

static int lnbh26_set_voltage(struct dvb_frontend *fe,
			      enum fe_sec_voltage voltage)
{
	int ret;
	u8 vout;
	const char *vsel;
	struct lnbh26_priv *priv = fe->sec_priv;

	switch (voltage) {
	case SEC_VOLTAGE_OFF:
		vout = LNBH26_CFG1_CH_VOUT_OFF(priv->ch);
		vsel = "Off";
		break;
	case SEC_VOLTAGE_13:
		vout = LNBH26_CFG1_CH_VOUT_13_000(priv->ch);
		vsel = "13V";
		break;
	case SEC_VOLTAGE_18:
		vout = LNBH26_CFG1_CH_VOUT_18_150(priv->ch);
		vsel = "18V";
		break;
	default:
		return -EINVAL;
	}

	mutex_lock(&priv->core->lock);
	UPDATE_CORE_CACHE(0, VSEL_MSK(priv->ch), vout);
	ret = lnbh26_update_registers(fe);
	mutex_unlock(&priv->core->lock);

	if (ret >= 0 && ret != 1)
		ret = -EIO;
	if (ret < 0) {
		dev_err(&priv->core->i2c->dev,
			"%s(): %s lnbh26 update registers error (%d)\n", vsel,
			__func__, ret);
		return ret;
	}
	if (voltage != SEC_VOLTAGE_OFF) {
		msleep(120);
		ret = lnbh26_read_vmon(priv);
	} else {
		msleep(20);
		ret = 0;
	}
	return ret;
}

static void lnbh26_release(struct dvb_frontend *fe)
{
	struct lnbh26_priv *priv = fe->sec_priv;

	dev_dbg(&priv->core->i2c->dev, "%s()\n", __func__);

	lnbh26_set_tone(fe, SEC_TONE_OFF);
	lnbh26_set_voltage(fe, SEC_VOLTAGE_OFF);

	kfree(priv);
	fe->sec_priv = NULL;
}

struct dvb_frontend *lnbh26_attach(struct dvb_frontend *fe,
				   struct lnbh26_device *core,
				   struct lnbh26_config *cfg)
{
	struct lnbh26_priv *priv;
	if (!core)
		return NULL;

	dev_dbg(&core->i2c->dev, "%s()\n", __func__);
	priv = kzalloc(sizeof(*priv), GFP_KERNEL);
	if (!priv)
		return NULL;

	priv->core = core;
	priv->ch = cfg->chan;

	mutex_lock(&priv->core->lock);
	UPDATE_CORE_CACHE(0, VSEL_MSK(priv->ch), cfg->data_config[0]);
	UPDATE_CORE_CACHE(1, CFG2_MSK(priv->ch), cfg->data_config[1]);
	UPDATE_CORE_CACHE(2, CFG3_MSK(priv->ch), cfg->data_config[2]);
	UPDATE_CORE_CACHE(3, CFG4_MSK(priv->ch), cfg->data_config[3]);
	mutex_unlock(&priv->core->lock);

	fe->sec_priv = priv;

	if (lnbh26_set_voltage(fe, SEC_VOLTAGE_OFF)) {
		dev_err(&priv->core->i2c->dev,
			"%s(): no LNBH26 found at I2C addr 0x%02x\n", __func__,
			priv->core->i2c_address);

		kfree(priv);
		fe->sec_priv = NULL;
		return NULL;
	}

	if (lnbh26_set_tone(fe, SEC_TONE_OFF)) {
		dev_err(&priv->core->i2c->dev,
			"%s(): no LNBH26 found at I2C addr 0x%02x\n", __func__,
			priv->core->i2c_address);

		kfree(priv);
		fe->sec_priv = NULL;
		return NULL;
	}

	fe->ops.release_sec = lnbh26_release;
	fe->ops.set_voltage = lnbh26_set_voltage;
	fe->ops.set_tone = lnbh26_set_tone;

	dev_info(&priv->core->i2c->dev, "%s(): attached at I2C addr 0x%02x\n",
		 __func__, priv->core->i2c_address);
	return fe;
}
EXPORT_SYMBOL_GPL(lnbh26_attach);

struct lnbh26_device *lnbh26_device_alloc(struct device *dev,
					  struct i2c_adapter *i2c,
					  u8 i2c_address, u8 common_cfg)
{
	struct lnbh26_device *core;
	int ret;

	dev_dbg(dev, "%s()\n", __func__);
	core = devm_kzalloc(dev, sizeof(*core), GFP_KERNEL);
	if (!core)
		return NULL;

	ret = devm_mutex_init(dev, &core->lock);
	if (ret)
		return NULL;

	core->i2c = i2c;
	core->i2c_address = (i2c_address >> 1);

	core->config_cache[0] = 0x00;
	core->config_cache[1] = 0x00;
	core->config_cache[2] = 0x00;
	core->config_cache[3] = common_cfg;

	return core;
}
EXPORT_SYMBOL_GPL(lnbh26_device_alloc);

MODULE_DESCRIPTION("STMicroelectronics LNBH26 driver");
MODULE_AUTHOR("Alexey A. Tugeev alx.tugeev@gmail.com");
MODULE_LICENSE("GPL v2");
