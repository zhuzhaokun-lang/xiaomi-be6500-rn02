先使用GitHub 开源项目 kortin99/miwifi-ssh-unlock 专门针对 RN02 1.0.64 适配了该漏洞：打开SSH, 再拆机TTL打断UBOOT,刷入固件,  以下全部由AI处理完成, 使用原厂UBOOT及1.0.64硬件驱动,  如有人能利用kexec或其他改成不拆机就方便很多,   机器TTL测量出来电压了1.8V  我用的3.3V没烧坏, 提前买个1.8V          分布目的让更加中国人有信息自由,

# 小米 BE6500 RN02 · 跨卷版 R1 · 路由/AP

**[下载固件](https://github.com/zhuzhaokun-lang/xiaomi-be6500-rn02/releases/download/rn02-r1/rn02-r1-firmware.zip)　[下载可选插件包](https://github.com/zhuzhaokun-lang/xiaomi-be6500-rn02/releases/download/rn02-r1/rn02-r1-optional.zip)　[校验文件](pool-r1/SHA256SUMS.txt)**

仅限 **RN02、128 MiB NAND、原厂 U-Boot、槽 0**。中文 LuCI，双频 Wi-Fi，1–3 口 LAN，4 口 WAN。样机初装后约 65 MiB 可用。

在 LuCI 的 **网络 → 路由/AP** 切换，默认路由模式。切到 AP 后，四个网口都可用，地址由主路由分配，本机不发 IP。上级 DHCP 不可用约 60 秒后，可直连 `192.168.31.1` 维护，获取地址后自动撤下。

| 当前系统 | 操作 |
| --- | --- |
| 小米原厂 1.0.64 | 用 TTL 和网线[首刷](FLASH.md)，再[升级到 R1](POOL.md)。 |
| 已装完整 v3 | 直接[用网线和 SSH 升级](POOL.md)，无需 TTL。 |
| 已装 R1 | 请勿重复执行第 2 步。按需[安装插件](OPTIONAL.md)。 |

> **先备份，写入时勿断电。** 刷机会清空配置和插件，首刷会删除原厂备用系统。禁止网页强刷。首刷仍属实验流程，失败可能需要 TTL 救援。
>
> 串口电平须与主板匹配。此样机为 1.8 V，勿直接接 3.3 V 或 5 V。

[LuCI 后台](http://192.168.31.1/) · 用户名 `root` · 初始密码留空。立即设置管理密码。无线默认关闭，设置 Wi-Fi 密码后再启用。

[发布页](https://github.com/zhuzhaokun-lang/xiaomi-be6500-rn02/releases/tag/rn02-r1) · [构建资料](BUILD.md) · [跨卷补丁](pool-r1/ubifs-rn02.patch) · Linux 6.18.67
