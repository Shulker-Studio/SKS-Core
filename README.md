# SKS-Core

> SKS Core — Shulker Studio Suite (SKS)

Shulker Studio Suite（SKS）核心底座插件：为各 SKS 子插件提供统一服务注册、离线玩家身份缓存、存储、配置、i18n、原生 Form 封装与安全传送工具。

> 当前仓库已完成模板初始化，核心功能待开发。

## 依赖

- 仅依赖 `LeviLamina`

## 构建（Server）

```bash
xmake f -y -p windows -a x64 -m release --target_type=server
xmake
```

构建产物位于 `bin/` 目录。

## 许可证

本项目采用 [GNU Affero General Public License v3.0](LICENSE) 开源协议。
