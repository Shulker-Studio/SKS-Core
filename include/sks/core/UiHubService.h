#pragma once

#include "sks/core/Macro.h"
#include "sks/core/Types.h"

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace sks::core {

class SksCore;

class UiHubService {
    struct Impl;
    std::unique_ptr<Impl> mImpl;

    UiHubService();
    ~UiHubService();
    friend class SksCore;

    void clearAll();

public:
    SKS_DISABLE_COPY_AND_MOVE(UiHubService);

    SKS_CORE_API bool registerEntry(HubEntry entry);
    SKS_CORE_API void unregisterEntry(std::string_view entryId);
    // /sks 表单严禁拷贝 HubEntry 回调，仅捕获 entryId 并在点击时调用 invokeEntry 实时查表执行
    SKS_CORE_API bool invokeEntry(std::string_view entryId, std::string_view playerXuid) const;
    SKS_CORE_NDAPI std::vector<std::string> getEntryIdsSorted() const;
    SKS_CORE_NDAPI std::string getEntryLabelKey(std::string_view entryId) const;
    SKS_CORE_NDAPI std::string getEntryIconPath(std::string_view entryId) const;
    SKS_CORE_NDAPI std::string getFormTitlePrefix(std::string_view formId) const;

    // 跨 DLL 共享的全局表单返回导航栈（由 SKS-Core 在 PlayerLeaveEvent 统一清理）
    SKS_CORE_API void
    pushNav(std::string_view ownerMod, std::string_view playerXuid, std::function<void(std::string_view)> reopenFn);
    SKS_CORE_API bool popAndOpenNav(std::string_view playerXuid);
    SKS_CORE_API void clearNav(std::string_view playerXuid);

    // 子插件 disable() 必调：同步移除该模块注册的全部入口与导航栈帧（防止析构已卸载 DLL 的 std::function）
    SKS_CORE_API void unregisterByOwner(std::string_view ownerMod);
};

} // namespace sks::core
