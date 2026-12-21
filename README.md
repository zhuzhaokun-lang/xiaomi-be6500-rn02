# 小米 BE6500 RN02 · ImmortalWrt

**[下载跨卷版 R1](https://github.com/zhuzhaokun-lang/xiaomi-be6500-rn02/releases/tag/rn02-pool-r1)　[刷机说明](POOL.md)　[校验文件](pool-r1/SHA256SUMS.txt)**

仅限 **RN02 · 128 MiB NAND · 原厂 U-Boot · 槽 0**。中文 LuCI，双频 Wi-Fi，1–3 口 LAN，4 口 WAN。插件、网页和配置共用一个可写区，样机断电重启后约 **65.35 MiB 可用**。

| 当前系统 | 刷机方法 |
| --- | --- |
| 小米原厂 1.0.64 | [先用 TTL 和网线安装 v3](FLASH.md)，完成插件区初始化，再升级 R1 |
| 本仓库完整三卷版 v3 | [网线 SSH 升级 R1](POOL.md)，无需 TTL |
| 已装跨卷版 R1 | 无需重刷 |

后台 [192.168.31.1](http://192.168.31.1/) · 用户名 `root` · **默认密码留空**。无线默认关闭。首次登录请设置管理密码和两路 Wi-Fi 密码，再启用无线。

> 升级会清空配置和插件。请先备份，不要在网页强刷。写入时严禁断电，故障恢复可能需要 TTL。

[基础源码与构建](BUILD.md) · [跨卷补丁](pool-r1/ubifs-rn02.patch)

ImmortalWrt SNAPSHOT r0-8cfdd7f · Linux 6.18.67
