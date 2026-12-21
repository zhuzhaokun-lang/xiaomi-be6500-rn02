# R1 可选插件和内核包

只适用于本仓库 **BE6500 RN02 跨卷版 R1 · Linux 6.18.67**。无需重刷或接 TTL。

[下载可选包](https://github.com/zhuzhaokun-lang/xiaomi-be6500-rn02/releases/download/rn02-r1/rn02-r1-optional.zip)，在电脑上解压，按需选一个目录。只上传要装的目录。

| 目录 | 内容 |
| --- | --- |
| `wireguard` | WireGuard 内核模块、命令行工具和 LuCI 协议支持 |
| `tailscale` | TUN、Tailscale 和中文 LuCI。安装后会启动服务，仍需自行登录。 |
| `zerotier` | TUN/TAP、ZeroTier 和中文 LuCI。不会自动加入网络。 |
| `netmods` | OpenClash、PassWall、HomeProxy 所需的可选内核模块，不含这三款应用。 |

## 安装 WireGuard、Tailscale 或 ZeroTier

在解压目录打开 PowerShell。以 WireGuard 为例，另两款把三行里的 `wireguard` 都换成 `tailscale` 或 `zerotier`。如已改 LAN 地址，请替换下方 IP。

```powershell
scp -O -r .\wireguard root@192.168.31.1:/tmp/
ssh root@192.168.31.1 "sh /tmp/wireguard/install.sh check"
```

看到 `SIMULATION_OK` 再执行安装。

```powershell
ssh root@192.168.31.1 "sh /tmp/wireguard/install.sh install"
```

## 只补内核模块

`all` 包含三款应用共用及各自所需的内核模块。只需一款时，将两处 `all` 换成 `openclash`、`passwall` 或 `homeproxy`。

```powershell
scp -O -r .\netmods root@192.168.31.1:/tmp/
ssh root@192.168.31.1 "sh /tmp/netmods/modules.sh all check"
```

看到 `SIMULATION_OK` 再安装。完成后，方便断网时重启一次。

```powershell
ssh root@192.168.31.1 "sh /tmp/netmods/modules.sh all install"
```

提示 `Already installed` 或 `ALREADY_INSTALLED` 表示已装好。校验、签名、内核或空间检查失败就停下，不要强装。应用本体和用户态依赖另装，请先确认空间。包内 `source` 目录是模块适配源码和测试记录，无需上传到路由器。
