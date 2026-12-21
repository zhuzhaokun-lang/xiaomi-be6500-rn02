# 小米 BE6500 RN02 · 跨卷版 R1

**[原厂 1.0.64 如何开启 SSH（作者原文）](https://github.com/zhuzhaokun-lang/xiaomi-be6500-rn02/releases/tag/rn02-r1)**　见发布页开头。

**[下载固件](https://github.com/zhuzhaokun-lang/xiaomi-be6500-rn02/releases/download/rn02-r1/rn02-r1-firmware.zip)　[下载可选插件包](https://github.com/zhuzhaokun-lang/xiaomi-be6500-rn02/releases/download/rn02-r1/rn02-r1-optional.zip)　[校验文件](pool-r1/SHA256SUMS.txt)**

仅限 **RN02 · 128 MiB NAND · 原厂 U-Boot · 槽 0**。中文 LuCI，双频 Wi-Fi，1–3 口 LAN，4 口 WAN。插件、配置共用可写区，样机冷启动后约有 65.35 MiB 可用。

| 现在用的系统 | 怎么做 |
| --- | --- |
| 小米原厂 1.0.64 | 下载固件。先按 [第 1 步](FLASH.md) 用 TTL 和网线完成过渡安装，再按 [第 2 步](POOL.md) 升到 R1。 |
| 已装本仓库完整 v3 | 下载同一个固件，只做 [第 2 步](POOL.md)。网线 SSH 升级，无需 TTL。 |
| 已装跨卷版 R1 | 无需刷机。按需[安装插件和内核包](OPTIONAL.md)。 |

> **刷机会清空设置和插件。** 先备份，禁止网页强刷，写入时不要断电。首刷会删除原厂备用系统，失败可能需要 TTL 救援。公开包尚未在第二台机器上完整复测。

后台 [192.168.31.1](http://192.168.31.1/) · 用户名 `root` · **初始密码留空**。首次登录请先设置管理密码。无线默认关闭，设置两路 Wi-Fi 密码后再启用。

[发布页](https://github.com/zhuzhaokun-lang/xiaomi-be6500-rn02/releases/tag/rn02-r1) · [构建资料](BUILD.md) · [跨卷补丁](pool-r1/ubifs-rn02.patch)

ImmortalWrt SNAPSHOT r0-8cfdd7f · Linux 6.18.67
