// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
/* Copyright (c) 2015, The Linux Foundation. All rights reserved. */
/* Copyright (c) 2020 Sartura Ltd. */

#include <linux/bitmap.h>
#include <linux/delay.h>
#include <linux/gpio/consumer.h>
#include <linux/io.h>
#include <linux/iopoll.h>
#include <linux/kernel.h>
#include <linux/mii.h>
#include <linux/module.h>
#include <linux/of_address.h>
#include <linux/of_mdio.h>
#include <linux/phy.h>
#include <linux/platform_device.h>
#include <linux/clk.h>
#include <linux/reset.h>

#define MDIO_MODE_REG				0x40
#define   MDIO_MODE_MDC_MODE			BIT(12)
/* 0 = Clause 22, 1 = Clause 45 */
#define   MDIO_MODE_C45				BIT(8)
#define   MDIO_MODE_DIV_MASK			GENMASK(7, 0)
#define     MDIO_MODE_DIV(x)			FIELD_PREP(MDIO_MODE_DIV_MASK, (x) - 1)
#define     MDIO_MODE_DIV_1			0x0
#define     MDIO_MODE_DIV_2			0x1
#define     MDIO_MODE_DIV_4			0x3
#define     MDIO_MODE_DIV_8			0x7
#define     MDIO_MODE_DIV_16			0xf
#define     MDIO_MODE_DIV_32			0x1f
#define     MDIO_MODE_DIV_64			0x3f
#define     MDIO_MODE_DIV_128			0x7f
#define     MDIO_MODE_DIV_256			0xff
#define MDIO_ADDR_REG				0x44
#define MDIO_DATA_WRITE_REG			0x48
#define MDIO_DATA_READ_REG			0x4c
#define MDIO_CMD_REG				0x50
#define MDIO_CMD_ACCESS_BUSY		BIT(16)
#define MDIO_CMD_ACCESS_START		BIT(8)
#define MDIO_CMD_ACCESS_CODE_READ	0
#define MDIO_CMD_ACCESS_CODE_WRITE	1
#define MDIO_CMD_ACCESS_CODE_C45_ADDR	0
#define MDIO_CMD_ACCESS_CODE_C45_WRITE	1
#define MDIO_CMD_ACCESS_CODE_C45_READ	2

#define IPQ4019_MDIO_TIMEOUT	10000
#define IPQ4019_MDIO_SLEEP		10

/* MDIO clock source frequency is fixed to 100M */
#define IPQ_MDIO_CLK_RATE	100000000
#define IPQ_UNIPHY_AHB_CLK_RATE	100000000
#define IPQ_UNIPHY_SYS_CLK_RATE	24000000

#define IPQ_PHY_SET_DELAY_US	100000

#define IPQ_HIGH_ADDR_PREFIX		0x18
#define IPQ_LOW_ADDR_PREFIX		0x10

#define EPHY_CFG			0xC90F018
#define GEPHY0_TX_CBCR			0xC800058
#define SRDS0_SYS_CBCR			0xC8001A8
#define SRDS1_SYS_CBCR			0xC8001AC
#define EPHY0_SYS_CBCR			0xC8001B0
#define EPHY1_SYS_CBCR			0xC8001B4
#define EPHY2_SYS_CBCR			0xC8001B8
#define EPHY3_SYS_CBCR			0xC8001BC
#define GCC_GEPHY_MISC			0xC800304

struct ipq4019_mdio_data {
	void __iomem	*membase;
	void __iomem *eth_ldo_rdy;
	void __iomem *eth_ldo_rdy_aux;
	void __iomem *rn02_pcs;
	struct reset_control *rn02_sys;
	bool rn02_prepared;
	struct clk *mdio_clk;
	unsigned int mdc_rate;
	bool mdc_rate_logged;
	bool uniphy_clks_enabled;
	bool mdio_clk_enabled;
	bool preinit_logged;
	struct clk *uniphy_clk[4];
	struct gpio_descs *reset_gpios;
	int (*preinit)(struct mii_bus *bus);
};

static const char * const ipq5332_uniphy_clk_names[] = {
	"uniphy0_ahb_clk", "uniphy0_sys_clk",
	"uniphy1_ahb_clk", "uniphy1_sys_clk",
};

static int ipq_mii_preinit(struct mii_bus *bus);

static unsigned long
ipq4019_mdio_get_clk_rate(struct ipq4019_mdio_data *priv)
{
	unsigned long rate;

	rate = priv->mdio_clk ? clk_get_rate(priv->mdio_clk) : 0;

	return rate ?: IPQ_MDIO_CLK_RATE;
}

static int ipq4019_mdio_wait_busy(struct mii_bus *bus)
{
	struct ipq4019_mdio_data *priv = bus->priv;
	unsigned int busy;

	return readl_poll_timeout(priv->membase + MDIO_CMD_REG, busy,
				  (busy & MDIO_CMD_ACCESS_BUSY) == 0,
				  IPQ4019_MDIO_SLEEP, IPQ4019_MDIO_TIMEOUT);
}

static int ipq4019_mdio_read_c45(struct mii_bus *bus, int mii_id, int mmd,
				 int reg)
{
	struct ipq4019_mdio_data *priv = bus->priv;
	unsigned int data;
	unsigned int cmd;

	if (ipq4019_mdio_wait_busy(bus))
		return -ETIMEDOUT;

	data = readl(priv->membase + MDIO_MODE_REG);

	data |= MDIO_MODE_C45;

	writel(data, priv->membase + MDIO_MODE_REG);

	/* issue the phy address and mmd */
	writel((mii_id << 8) | mmd, priv->membase + MDIO_ADDR_REG);

	/* issue reg */
	writel(reg, priv->membase + MDIO_DATA_WRITE_REG);

	cmd = MDIO_CMD_ACCESS_START | MDIO_CMD_ACCESS_CODE_C45_ADDR;

	/* issue read command */
	writel(cmd, priv->membase + MDIO_CMD_REG);

	/* Wait read complete */
	if (ipq4019_mdio_wait_busy(bus))
		return -ETIMEDOUT;

	cmd = MDIO_CMD_ACCESS_START | MDIO_CMD_ACCESS_CODE_C45_READ;

	writel(cmd, priv->membase + MDIO_CMD_REG);

	if (ipq4019_mdio_wait_busy(bus))
		return -ETIMEDOUT;

	/* Read and return data */
	return readl(priv->membase + MDIO_DATA_READ_REG);
}

static int ipq4019_mdio_read_c22(struct mii_bus *bus, int mii_id, int regnum)
{
	struct ipq4019_mdio_data *priv = bus->priv;
	unsigned int data;
	unsigned int cmd;

	if (ipq4019_mdio_wait_busy(bus))
		return -ETIMEDOUT;

	data = readl(priv->membase + MDIO_MODE_REG);

	data &= ~MDIO_MODE_C45;

	writel(data, priv->membase + MDIO_MODE_REG);

	/* issue the phy address and reg */
	writel((mii_id << 8) | regnum, priv->membase + MDIO_ADDR_REG);

	cmd = MDIO_CMD_ACCESS_START | MDIO_CMD_ACCESS_CODE_READ;

	/* issue read command */
	writel(cmd, priv->membase + MDIO_CMD_REG);

	/* Wait read complete */
	if (ipq4019_mdio_wait_busy(bus))
		return -ETIMEDOUT;

	/* Read and return data */
	return readl(priv->membase + MDIO_DATA_READ_REG);
}

static int ipq4019_mdio_write_c45(struct mii_bus *bus, int mii_id, int mmd,
				  int reg, u16 value)
{
	struct ipq4019_mdio_data *priv = bus->priv;
	unsigned int data;
	unsigned int cmd;

	if (ipq4019_mdio_wait_busy(bus))
		return -ETIMEDOUT;

	data = readl(priv->membase + MDIO_MODE_REG);

	data |= MDIO_MODE_C45;

	writel(data, priv->membase + MDIO_MODE_REG);

	/* issue the phy address and mmd */
	writel((mii_id << 8) | mmd, priv->membase + MDIO_ADDR_REG);

	/* issue reg */
	writel(reg, priv->membase + MDIO_DATA_WRITE_REG);

	cmd = MDIO_CMD_ACCESS_START | MDIO_CMD_ACCESS_CODE_C45_ADDR;

	writel(cmd, priv->membase + MDIO_CMD_REG);

	if (ipq4019_mdio_wait_busy(bus))
		return -ETIMEDOUT;

	/* issue write data */
	writel(value, priv->membase + MDIO_DATA_WRITE_REG);

	cmd = MDIO_CMD_ACCESS_START | MDIO_CMD_ACCESS_CODE_C45_WRITE;
	writel(cmd, priv->membase + MDIO_CMD_REG);

	/* Wait write complete */
	if (ipq4019_mdio_wait_busy(bus))
		return -ETIMEDOUT;

	return 0;
}

static int ipq4019_mdio_write_c22(struct mii_bus *bus, int mii_id, int regnum,
				  u16 value)
{
	struct ipq4019_mdio_data *priv = bus->priv;
	unsigned int data;
	unsigned int cmd;

	if (ipq4019_mdio_wait_busy(bus))
		return -ETIMEDOUT;

	/* Enter Clause 22 mode */
	data = readl(priv->membase + MDIO_MODE_REG);

	data &= ~MDIO_MODE_C45;

	writel(data, priv->membase + MDIO_MODE_REG);

	/* issue the phy address and reg */
	writel((mii_id << 8) | regnum, priv->membase + MDIO_ADDR_REG);

	/* issue write data */
	writel(value, priv->membase + MDIO_DATA_WRITE_REG);

	/* issue write command */
	cmd = MDIO_CMD_ACCESS_START | MDIO_CMD_ACCESS_CODE_WRITE;

	writel(cmd, priv->membase + MDIO_CMD_REG);

	/* Wait write complete */
	if (ipq4019_mdio_wait_busy(bus))
		return -ETIMEDOUT;

	return 0;
}

static int ipq4019_mdio_set_div(struct ipq4019_mdio_data *priv)
{
	unsigned long ahb_rate;
	int div;
	u32 val;

	ahb_rate = ipq4019_mdio_get_clk_rate(priv);

	/* MDC rate is ahb_rate/(MDIO_MODE_DIV + 1)
	 * While supported, internal documentation doesn't
	 * assure correct functionality of the MDIO bus
	 * with divider of 1, 2 or 4.
	 */
	for (div = 8; div <= 256; div *= 2) {
		/* The requested rate is supported by the div */
		if (priv->mdc_rate == DIV_ROUND_UP(ahb_rate, div)) {
			val = readl(priv->membase + MDIO_MODE_REG);
			val &= ~MDIO_MODE_DIV_MASK;
			val |= MDIO_MODE_DIV(div);
			writel(val, priv->membase + MDIO_MODE_REG);

			return 0;
		}
	}

	/* The requested rate is not supported */
	return -EINVAL;
}

static inline void qca8386_split_addr(u32 regaddr, u16 *r1, u16 *r2,
				      u16 *page, u16 *switch_phy_id)
{
	*r1 = regaddr & 0x1c;
	regaddr >>= 5;
	*r2 = regaddr & 0x7;
	regaddr >>= 3;
	*page = regaddr & 0xffff;
	regaddr >>= 16;
	*switch_phy_id = regaddr & 0xff;
}

static int qca8386_read(struct mii_bus *bus, u32 reg, u32 *value)
{
	u16 r1, r2, page, switch_phy_id;
	int lo, hi, ret;

	qca8386_split_addr(reg, &r1, &r2, &page, &switch_phy_id);
	ret = bus->write(bus, IPQ_HIGH_ADDR_PREFIX | (switch_phy_id >> 5),
			 switch_phy_id & 0x1f, page);
	if (ret)
		return ret;

	/* The QCA8386 page selector must settle before the data cycles. */
	udelay(100);
	lo = bus->read(bus, IPQ_LOW_ADDR_PREFIX | r2, r1);
	if (lo < 0)
		return lo;
	hi = bus->read(bus, IPQ_LOW_ADDR_PREFIX | r2, r1 | BIT(1));
	if (hi < 0)
		return hi;
	*value = (u32)hi << 16 | (u16)lo;
	return *value == U32_MAX ? -ENODEV : 0;
}

static int qca8386_write(struct mii_bus *bus, u32 reg, u32 val)
{
	u16 r1, r2, page, switch_phy_id;
	int ret;

	qca8386_split_addr(reg, &r1, &r2, &page, &switch_phy_id);
	ret = bus->write(bus, IPQ_HIGH_ADDR_PREFIX | (switch_phy_id >> 5),
			 switch_phy_id & 0x1f, page);
	if (ret)
		return ret;

	/* The QCA8386 page selector must settle before the data cycles. */
	udelay(100);
	ret = bus->write(bus, IPQ_LOW_ADDR_PREFIX | r2, r1, lower_16_bits(val));
	if (ret)
		return ret;
	return bus->write(bus, IPQ_LOW_ADDR_PREFIX | r2, r1 | BIT(1),
			  upper_16_bits(val));
}

static int qca8386_clock_update(struct mii_bus *bus, u32 reg,
				  u32 clear, u32 set)
{
	u32 val;
	int ret;

	ret = qca8386_read(bus, reg, &val);
	if (ret)
		return ret;
	return qca8386_write(bus, reg, (val & ~clear) | set);
}

static int qca8386_clk_reset(struct mii_bus *bus, u32 reg)
{
	u32 val;
	int ret;

	ret = qca8386_read(bus, reg, &val);
	if (ret)
		return ret;
	val |= BIT(2);
	ret = qca8386_write(bus, reg, val);
	if (ret)
		return ret;
	usleep_range(20000, 21000);
	return qca8386_write(bus, reg, val & ~BIT(2));
}

static int qca8386_clock_init(struct mii_bus *bus)
{
	static const u32 sys_clocks[] = {
		SRDS0_SYS_CBCR, SRDS1_SYS_CBCR,
		EPHY0_SYS_CBCR, EPHY1_SYS_CBCR, EPHY2_SYS_CBCR, EPHY3_SYS_CBCR,
	};
	const char *phase = "serdes-enable";
	u32 reg = 0;
	int i, ret;

	for (i = 0; i < 2; i++) {
		reg = sys_clocks[i];
		ret = qca8386_clock_update(bus, reg, 0, BIT(0));
		if (ret)
			goto failed;
	}
	phase = "serdes-reset";
	for (i = 0; i < 2; i++) {
		reg = sys_clocks[i];
		ret = qca8386_clk_reset(bus, reg);
		if (ret)
			goto failed;
	}
	phase = "gephy-disable";
	for (i = 0; i < 8; i++) {
		reg = GEPHY0_TX_CBCR + i * 0x20;
		ret = qca8386_clock_update(bus, reg, BIT(0), 0);
		if (ret)
			goto failed;
	}
	phase = "ephy-enable";
	for (i = 2; i < ARRAY_SIZE(sys_clocks); i++) {
		reg = sys_clocks[i];
		ret = qca8386_clock_update(bus, reg, 0, BIT(0));
		if (ret)
			goto failed;
	}
	phase = "ephy-reset";
	for (i = 2; i < ARRAY_SIZE(sys_clocks); i++) {
		reg = sys_clocks[i];
		ret = qca8386_clk_reset(bus, reg);
		if (ret)
			goto failed;
	}
	phase = "gephy-config";
	reg = GCC_GEPHY_MISC;
	ret = qca8386_clock_update(bus, reg, GENMASK(4, 0), 0);
	if (ret)
		goto failed;
	phase = "ephy-config";
	reg = EPHY_CFG;
	ret = qca8386_clock_update(bus, reg, GENMASK(21, 20), 0);
	if (ret)
		goto failed;
	usleep_range(10000, 11000);
	return 0;

failed:
	dev_err(bus->parent, "QCA8386 clock setup failed: phase=%s reg=0x%08x ret=%d\n",
		phase, reg, ret);
	return ret;
}

static int ipq_mii_preinit(struct mii_bus *bus)
{
	struct ipq4019_mdio_data *priv = bus->priv;
	static const unsigned int rates[] = { 1562500, 2500000, 6250000 };
	unsigned int original_rate = priv->mdc_rate;
	unsigned int i, attempt;
	u32 value;
	int phy_id, ret;

	if (!of_machine_is_compatible("xiaomi,be6500"))
		return qca8386_clock_init(bus);

	/* Check the switch's paged registers before starting any clock writes.
	 * The final rate matches the divider observed on the working stock unit.
	 */
	for (i = 0; i < ARRAY_SIZE(rates); i++) {
		priv->mdc_rate = rates[i];
		ret = ipq4019_mdio_set_div(priv);
		if (ret)
			continue;

		phy_id = bus->read(bus, 1, MII_PHYSID1);
		for (attempt = 0; attempt < 6; attempt++) {
			ret = qca8386_read(bus, SRDS0_SYS_CBCR, &value);
			if (!ret) {
				dev_info(bus->parent,
					 "RN02 QCA8386 ready at MDC %u Hz after %u retries (PHY ID %04x)\n",
					 rates[i], attempt, phy_id);
				return qca8386_clock_init(bus);
			}
			msleep(100);
		}

		dev_warn(bus->parent,
			 "RN02 QCA8386 no paged reply at MDC %u Hz (PHY ID %04x, error %d)\n",
			 rates[i], phy_id, ret);
	}

	priv->mdc_rate = original_rate;
	ipq4019_mdio_set_div(priv);
	return -ENODEV;
}

static int ipq_mdio_reset_devices(struct mii_bus *bus)
{
	struct ipq4019_mdio_data *priv = bus->priv;
	unsigned long *values;

	if (!priv->reset_gpios)
		return 0;

	values = bitmap_zalloc(priv->reset_gpios->ndescs, GFP_KERNEL);
	if (!values)
		return -ENOMEM;

	bitmap_fill(values, priv->reset_gpios->ndescs);
	gpiod_set_array_value_cansleep(priv->reset_gpios->ndescs,
					priv->reset_gpios->desc,
					priv->reset_gpios->info, values);
	msleep(of_machine_is_compatible("xiaomi,be6500") ? 200 : 100);

	bitmap_zero(values, priv->reset_gpios->ndescs);
	gpiod_set_array_value_cansleep(priv->reset_gpios->ndescs,
					priv->reset_gpios->desc,
					priv->reset_gpios->info, values);
	bitmap_free(values);
	msleep(of_machine_is_compatible("xiaomi,be6500") ? 200 : 100);

	return 0;
}

static int ipq_mdio_prepare_uniphy(struct mii_bus *bus)
{
	struct ipq4019_mdio_data *priv = bus->priv;
	struct device *dev = bus->parent;
	unsigned long rate;
	int i, ret;

	if (!of_property_read_bool(dev->of_node, "mdio_clk_fixup") ||
	    priv->uniphy_clks_enabled)
		return 0;

	for (i = 0; i < ARRAY_SIZE(priv->uniphy_clk); i++) {
		if (!priv->uniphy_clk[i])
			continue;

		rate = (i & 1) ? IPQ_UNIPHY_SYS_CLK_RATE :
			IPQ_UNIPHY_AHB_CLK_RATE;
		ret = clk_set_rate(priv->uniphy_clk[i], rate);
		if (ret) {
			dev_err_probe(dev, ret,
				      "failed to set %s to %luHz\n",
				      ipq5332_uniphy_clk_names[i], rate);
			goto unwind;
		}

		ret = clk_prepare_enable(priv->uniphy_clk[i]);
		if (ret) {
			dev_err_probe(dev, ret,
				      "failed to enable %s\n",
				      ipq5332_uniphy_clk_names[i]);
			goto unwind;
		}
	}

	priv->uniphy_clks_enabled = true;
	dev_info(dev, "IPQ5332 UNIPHY clocks prepared before MDIO reset\n");

	return 0;

unwind:
	while (i--)
		clk_disable_unprepare(priv->uniphy_clk[i]);
	return ret;
}

static void ipq_mdio_disable_clocks(void *data)
{
	struct ipq4019_mdio_data *priv = data;
	int i;

	if (priv->mdio_clk_enabled) {
		clk_disable_unprepare(priv->mdio_clk);
		priv->mdio_clk_enabled = false;
	}
	if (priv->uniphy_clks_enabled) {
		for (i = ARRAY_SIZE(priv->uniphy_clk); i-- > 0;)
			clk_disable_unprepare(priv->uniphy_clk[i]);
		priv->uniphy_clks_enabled = false;
	}
}

/* RN02 routes the fixed 2500BASE-X CPU link through IPQ5332 PCS0.
 * The stock automatic boot path does not enter the Ethernet console.
 * Set the board's SGMII+ analogue parameters while GPIO45 holds the
 * external switch in reset. The PCS driver takes over at phylink start.
 */
static int rn02_prepare_cpu_link(struct mii_bus *bus)
{
	struct ipq4019_mdio_data *priv = bus->priv;
	void __iomem *pcs = priv->rn02_pcs;
	u32 start_mode, start_misc, cal, mode, misc;
	int ret;

	if (!pcs || priv->rn02_prepared)
		return 0;

	start_mode = readl(pcs + 0x46c);
	start_misc = readl(pcs + 0x21c);
	writel(0xa882, pcs + 0x21c);
	writel(0x50, pcs + 0x218);
	writel(0x2bf, pcs + 0x780);
	fsleep(500);
	writel(0x2ff, pcs + 0x780);
	fsleep(500);
	writel(0x820, pcs + 0x46c);
	ret = reset_control_assert(priv->rn02_sys);
	if (ret)
		return ret;
	fsleep(100);
	ret = reset_control_deassert(priv->rn02_sys);
	if (ret)
		return ret;
	fsleep(100);
	ret = readl_poll_timeout(pcs + 0x1e0, cal,
				 cal != U32_MAX && (cal & BIT(7)), 1000, 100000);
	mode = readl(pcs + 0x46c);
	misc = readl(pcs + 0x21c);
	dev_info(bus->parent,
		 "RN02 early PCS0: mode %#x -> %#x, misc %#x -> %#x, calibration %#x, ret %d\n",
		 start_mode, mode, start_misc, misc, cal, ret);
	if (ret || mode != 0x820 || misc != 0xa882)
		return ret ?: -EIO;

	priv->rn02_prepared = true;
	return 0;
}

static int ipq_mdio_reset(struct mii_bus *bus)
{
	struct ipq4019_mdio_data *priv = bus->priv;
	unsigned long ahb_rate;
	unsigned long reported_rate;
	unsigned int div;
	u32 val;
	int ret;

	ret = ipq_mdio_prepare_uniphy(bus);
	if (ret)
		return ret;

	/* To indicate CMN_PLL that ethernet_ldo has been ready if platform resource 1
	 * is specified in the device tree.
	 */
	if (priv->eth_ldo_rdy) {
		val = readl(priv->eth_ldo_rdy);
		val |= BIT(0);
		writel(val, priv->eth_ldo_rdy);
		fsleep(IPQ_PHY_SET_DELAY_US);
	}

	/* RN02 has a second Ethernet LDO gate in the other UNIPHY bank. */
	if (priv->eth_ldo_rdy_aux) {
		u32 first = readl(priv->eth_ldo_rdy);

		val = readl(priv->eth_ldo_rdy_aux);
		writel(val | BIT(0), priv->eth_ldo_rdy_aux);
		fsleep(IPQ_PHY_SET_DELAY_US);
		dev_info(bus->parent, "RN02 Ethernet LDO gates: primary %#x, secondary %#x -> %#x\n",
			 first, val, readl(priv->eth_ldo_rdy_aux));
	}

	ret = rn02_prepare_cpu_link(bus);
	if (ret)
		goto err_clocks;

	ret = ipq_mdio_reset_devices(bus);
	if (ret)
		goto err_clocks;

	mdelay(10);

	/* Configure MDIO only after the external switch reset is released. */
	ret = clk_set_rate(priv->mdio_clk, IPQ_MDIO_CLK_RATE);
	if (ret)
		goto err_clocks;

	if (!priv->mdio_clk_enabled) {
		ret = clk_prepare_enable(priv->mdio_clk);
		if (ret)
			goto err_clocks;
		priv->mdio_clk_enabled = true;
	}

	ret = ipq4019_mdio_set_div(priv);
	reported_rate = priv->mdio_clk ? clk_get_rate(priv->mdio_clk) : 0;
	ahb_rate = ipq4019_mdio_get_clk_rate(priv);
	val = readl(priv->membase + MDIO_MODE_REG);
	div = FIELD_GET(MDIO_MODE_DIV_MASK, val) + 1;
	if (ret) {
		dev_err(bus->parent,
			"MDC setup failed: requested=%uHz reported-source=%luHz source=%luHz current-divider=%u effective=%luHz mode=0x%08x error=%d\n",
			priv->mdc_rate, reported_rate, ahb_rate, div,
			DIV_ROUND_UP(ahb_rate, div), val, ret);
		goto err_clocks;
	}

	if (priv->preinit) {
		ret = priv->preinit(bus);
		if (ret)
			goto err_clocks;
	}

	if (priv->preinit && !priv->preinit_logged) {
		dev_info(bus->parent, "MDIO QCA8386 preinit completed before child scan\n");
		priv->preinit_logged = true;
	}

	if (!priv->mdc_rate_logged) {
		dev_info(bus->parent,
			 "MDC configured: requested=%uHz reported-source=%luHz source=%luHz divider=%u effective=%luHz mode=0x%08x\n",
			 priv->mdc_rate, reported_rate, ahb_rate, div,
			 DIV_ROUND_UP(ahb_rate, div), val);
		priv->mdc_rate_logged = true;
	}

	return 0;

err_clocks:
	ipq_mdio_disable_clocks(priv);
	return ret;
}

static void ipq4019_mdio_select_mdc_rate(struct platform_device *pdev,
					 struct ipq4019_mdio_data *priv)
{
	unsigned long ahb_rate;
	int div;
	u32 val;

	/* MDC rate defined in DT, we don't have to decide a default value */
	if (!of_property_read_u32(pdev->dev.of_node, "clock-frequency",
				  &priv->mdc_rate))
		return;

	ahb_rate = ipq4019_mdio_get_clk_rate(priv);

	/* Check what is the current div set */
	val = readl(priv->membase + MDIO_MODE_REG);
	div = FIELD_GET(MDIO_MODE_DIV_MASK, val);

	/* div is not set to the default value of /256
	 * Probably someone changed that (bootloader, other drivers)
	 * Keep this and don't overwrite it.
	 */
	if (div != MDIO_MODE_DIV_256) {
		priv->mdc_rate = DIV_ROUND_UP(ahb_rate, div + 1);
		return;
	}

	/* If div is /256 assume nobody have set this value and
	 * try to find one MDC rate that is close the 802.3 spec of
	 * 2.5MHz
	 */
	for (div = 256; div >= 8; div /= 2) {
		/* Stop as soon as we found a divider that
		 * reached the closest value to 2.5MHz
		 */
		if (DIV_ROUND_UP(ahb_rate, div) > 2500000)
			break;

		priv->mdc_rate = DIV_ROUND_UP(ahb_rate, div);
	}
}

static void __iomem *ipq_mdio_map_uniphy_clkout(struct device *dev,
					       unsigned int index)
{
	const unsigned int clkout_offset = 0x610;
	struct device_node *pcs;
	struct resource res;
	void __iomem *gate;
	int ret;

	pcs = of_parse_phandle(dev->of_node, "qcom,eth-ldo-pcs", index);
	if (!pcs)
		return ERR_PTR(-EINVAL);
	ret = of_address_to_resource(pcs, 0, &res);
	of_node_put(pcs);
	if (ret)
		return ERR_PTR(ret);
	if (resource_size(&res) < clkout_offset + sizeof(u32))
		return ERR_PTR(-EINVAL);

	/* PCS owns its register bank. Only map the early clock-output gate. */
	gate = devm_ioremap(dev, res.start + clkout_offset, sizeof(u32));
	return gate ?: ERR_PTR(-ENOMEM);
}

static int ipq4019_mdio_probe(struct platform_device *pdev)
{
	struct ipq4019_mdio_data *priv;
	struct mii_bus *bus;
	struct resource *res;
	struct clk *eth_ref;
	int ret;

	bus = devm_mdiobus_alloc_size(&pdev->dev, sizeof(*priv));
	if (!bus)
		return -ENOMEM;

	priv = bus->priv;

	priv->membase = devm_platform_ioremap_resource(pdev, 0);
	if (IS_ERR(priv->membase))
		return PTR_ERR(priv->membase);

	priv->mdio_clk = devm_clk_get_optional(&pdev->dev, "gcc_mdio_ahb_clk");
	if (IS_ERR(priv->mdio_clk))
		return PTR_ERR(priv->mdio_clk);

	for (ret = 0; ret < ARRAY_SIZE(priv->uniphy_clk); ret++) {
		priv->uniphy_clk[ret] = devm_clk_get_optional(&pdev->dev,
								ipq5332_uniphy_clk_names[ret]);
		if (IS_ERR(priv->uniphy_clk[ret]))
			return dev_err_probe(&pdev->dev,
					     PTR_ERR(priv->uniphy_clk[ret]),
				      "failed to get %s\n",
				      ipq5332_uniphy_clk_names[ret]);
	}

	priv->reset_gpios = devm_gpiod_get_array_optional(&pdev->dev,
							 "phy-reset",
							 of_machine_is_compatible("xiaomi,be6500") ?
							 GPIOD_OUT_HIGH : GPIOD_OUT_LOW);
	if (IS_ERR(priv->reset_gpios))
		return dev_err_probe(&pdev->dev, PTR_ERR(priv->reset_gpios),
				      "failed to get phy-reset-gpios\n");

	/* The switch needs its reference clock before its reset is released. */
	eth_ref = devm_clk_get_optional_enabled(&pdev->dev, "eth-ref");
	if (IS_ERR(eth_ref))
		return dev_err_probe(&pdev->dev, PTR_ERR(eth_ref),
				      "failed to enable switch reference clock\n");
	if (eth_ref)
		dev_info(&pdev->dev, "switch reference clock enabled at %lu Hz\n",
			 clk_get_rate(eth_ref));

	ipq4019_mdio_select_mdc_rate(pdev, priv);
	/* The platform resource is provided on the chipset IPQ5018 */
	/* This resource is optional */
	res = platform_get_resource(pdev, IORESOURCE_MEM, 1);
	if (res) {
		priv->eth_ldo_rdy = devm_ioremap_resource(&pdev->dev, res);
		if (IS_ERR(priv->eth_ldo_rdy))
			return PTR_ERR(priv->eth_ldo_rdy);
	}

	if (of_property_present(pdev->dev.of_node, "qcom,eth-ldo-pcs")) {
		priv->eth_ldo_rdy = ipq_mdio_map_uniphy_clkout(&pdev->dev, 0);
		if (IS_ERR(priv->eth_ldo_rdy))
			return PTR_ERR(priv->eth_ldo_rdy);
		priv->eth_ldo_rdy_aux = ipq_mdio_map_uniphy_clkout(&pdev->dev, 1);
		if (IS_ERR(priv->eth_ldo_rdy_aux))
			return PTR_ERR(priv->eth_ldo_rdy_aux);
	}

	if (of_machine_is_compatible("xiaomi,be6500") &&
	    of_property_read_bool(pdev->dev.of_node, "qcom,rn02-early-pcs0")) {
		struct device_node *pcs;
		struct resource r;

		if (!priv->eth_ldo_rdy_aux || !priv->reset_gpios)
			return -EINVAL;
		pcs = of_parse_phandle(pdev->dev.of_node, "qcom,eth-ldo-pcs", 0);
		if (!pcs)
			return -EINVAL;
		ret = of_address_to_resource(pcs, 0, &r);
		of_node_put(pcs);
		if (ret || r.start != 0x07a00000 || resource_size(&r) < 0x784)
			return -EINVAL;
		priv->rn02_pcs = devm_ioremap(&pdev->dev, r.start, 0x784);
		if (!priv->rn02_pcs)
			return -ENOMEM;
		priv->rn02_sys = devm_reset_control_get_exclusive(&pdev->dev,
								 "uniphy0-sys");
		if (IS_ERR(priv->rn02_sys))
			return dev_err_probe(&pdev->dev, PTR_ERR(priv->rn02_sys),
					     "RN02 PCS0 system reset unavailable\n");
	}

	bus->name = "ipq4019_mdio";
	bus->read = ipq4019_mdio_read_c22;
	bus->write = ipq4019_mdio_write_c22;
	bus->read_c45 = ipq4019_mdio_read_c45;
	bus->write_c45 = ipq4019_mdio_write_c45;
	bus->reset = ipq_mdio_reset;
	bus->parent = &pdev->dev;
	snprintf(bus->id, MII_BUS_ID_SIZE, "%s%d", pdev->name, pdev->id);
	if (of_property_read_bool(pdev->dev.of_node, "mdio_clk_fixup"))
		priv->preinit = ipq_mii_preinit;

	ret = devm_add_action_or_reset(&pdev->dev, ipq_mdio_disable_clocks, priv);
	if (ret)
		return ret;

	ret = of_mdiobus_register(bus, pdev->dev.of_node);
	if (ret) {
		dev_err(&pdev->dev, "Cannot register MDIO bus!\n");
		return ret;
	}

	platform_set_drvdata(pdev, bus);

	return 0;
}

static void ipq4019_mdio_remove(struct platform_device *pdev)
{
	struct mii_bus *bus = platform_get_drvdata(pdev);

	mdiobus_unregister(bus);
}

static const struct of_device_id ipq4019_mdio_dt_ids[] = {
	{ .compatible = "qcom,ipq4019-mdio" },
	{ .compatible = "qcom,ipq5018-mdio" },
	{ }
};
MODULE_DEVICE_TABLE(of, ipq4019_mdio_dt_ids);

static struct platform_driver ipq4019_mdio_driver = {
	.probe = ipq4019_mdio_probe,
	.remove = ipq4019_mdio_remove,
	.driver = {
		.name = "ipq4019-mdio",
		.of_match_table = ipq4019_mdio_dt_ids,
	},
};

module_platform_driver(ipq4019_mdio_driver);

MODULE_DESCRIPTION("ipq4019 MDIO interface driver");
MODULE_AUTHOR("Qualcomm Atheros");
MODULE_LICENSE("Dual BSD/GPL");
