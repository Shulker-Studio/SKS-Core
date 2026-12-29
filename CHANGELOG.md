# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

## [0.1.0] - 2026-12-29

### Added
- **ABI & Foundation (`SKS_CORE_API`)**: Exported public service contracts, `CoreReloadEvent`, and `PagedSimpleForm` helpers for downstream SKS modules.
- **SQLite3 WAL Database (`DbService`)**: Unified connection management with per-module schema migrations, synchronous queries, and a single-threaded async write queue.
- **Offline Player Identity Cache (`IdentityService`)**: Cached `UUID <-> XUID <-> Name` resolution with automatic player join/update tracking.
- **Cross-DLL UI Hub (`UiHubService`)**: Centralized `/sks` hub registration, semantic `FormId` prefixes, and cross-module navigation back stack.
- **Lightweight Placeholder Engine (`PlaceholderService`)**: Single-pass `%key%` / `%key|fallback%` parsing with anti-injection guarantees and owner-scoped unregistration.
- **Commands & Localization**: Added `/sks` (`version`/`services`/`reload`) and standalone top-level `/papi` (`list`/`parse`) commands with `zh_CN` and `en_US` language files.

### Changed
- Initialize `SKS-Core` repository from `Shulker-Studio/levilamina-mod-template` (AGPL-3.0).
