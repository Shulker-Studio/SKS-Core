# SKS-Core

> SKS Core — Shulker Studio Suite (SKS)

Shulker Studio Suite（SKS）核心底座插件：为各 SKS 子插件提供统一 SQLite3 WAL 数据库、离线玩家身份缓存、跨 DLL UI 导航中心、单遍防注入 PAPI 占位符引擎与公共事件/服务契约。

当前版本：**`v0.1.0`**（[Releases](https://github.com/Shulker-Studio/SKS-Core/releases)）｜适用环境：**Windows x64 Server · LeviLamina `26.60.*`**

## 核心功能

- **SQLite3 WAL 数据库（`DbService`）**：统一连接管理、按模块版本迁移、同步查询与单写线程异步写队列。
- **离线玩家身份缓存（`IdentityService`）**：维护 `UUID <-> XUID <-> Name` 缓存并自动跟踪玩家进服与改名。
- **跨 DLL UI 中心（`UiHubService`）**：提供 `/sks` 套件主菜单入口注册、语义化 `FormId` 前缀、返回栈与 `PagedSimpleForm` 分页辅助。
- **轻量占位符引擎（`PlaceholderService`）**：单遍 `%key%` / `%key|fallback%` 解析，防递归注入，支持按 `ownerMod` 卸载清理。
- **热重载与公共契约**：提供 `CoreReloadEvent` 及 `SKS_CORE_API` 导出接口，支撑下游插件低耦合协作。

## 依赖

- 必需：`LeviLamina 26.60.*`

## 安装

使用 [lip](https://github.com/futrime/lip) 安装（推荐）：

```bash
lip install github.com/Shulker-Studio/SKS-Core
```

或前往 [GitHub Releases](https://github.com/Shulker-Studio/SKS-Core/releases) 下载 `SKS-Core-server-windows-x64.zip`，解压至服务器 `mods/` 目录。

## 指令

| 指令 | 权限 | 说明 |
| :--- | :--- | :--- |
| `/sks` | 全员（仅玩家） | 打开 SKS 统一功能主菜单 |
| `/sks version` | 全员 | 查看已加载的 `SKS-*` 模块版本 |
| `/sks reload` | OP（`GameDirectors`） | 重载 Core 配置（禁热改 `dbPath`）并广播 `CoreReloadEvent` |
| `/sks services [name]` | OP（`GameDirectors`） | 查看已注册的 Core 导出服务与动态服务 |
| `/papi list` | OP（`GameDirectors`） | 列出所有已注册 PAPI 占位符及所属模块 |
| `/papi parse <text>` | OP（`GameDirectors`） | 以执行者身份单遍解析测试文本 |

## 内置 PAPI 占位符

- `player_name`：玩家名称
- `player_xuid`：玩家 XUID
- `player_dim`：玩家当前维度
- `server_online`：当前在线玩家数

## 开发者接入

在下游插件的 `xmake.lua` 中引入 `Shulker-Studio/xmake-repo`：

```lua
add_repositories("shulker-repo https://github.com/Shulker-Studio/xmake-repo.git")
add_requires("sks-core 0.1.0", {configs = {target_type = get_config("target_type")}})
```

## 构建（Server）

```bash
xmake f -y -p windows -a x64 -m release --target_type=server
xmake
```

构建产物位于 `bin/` 目录。

## 许可证

本项目采用 [GNU Affero General Public License v3.0](LICENSE) 开源协议。
