#pragma once

#include "sks/core/Core.h"
#include "sks/core/UiHubService.h"

#include "ll/api/form/SimpleForm.h"

#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace sks::ui {

[[nodiscard]] inline std::string formatTitle(std::string_view formId, std::string_view rawTitle) {
    auto prefix = sks::core::uiHub().getFormTitlePrefix(formId);
    if (prefix.empty()) {
        return std::string{rawTitle};
    }
    prefix.append(rawTitle);
    return prefix;
}

class PagedSimpleForm {
public:
    static constexpr size_t kDefaultPageSize = 10;

    struct Item {
        std::string                  label;
        std::string                  iconPath;
        std::function<void(Player&)> onClick;
    };

    explicit PagedSimpleForm(
        std::string formId,
        std::string title,
        std::string content  = {},
        size_t      pageSize = kDefaultPageSize
    )
    : mState(
          std::make_shared<State>(State{
              .formId    = std::move(formId),
              .title     = std::move(title),
              .content   = std::move(content),
              .pageSize  = pageSize == 0 ? kDefaultPageSize : pageSize,
              .prevLabel = "上一页",
              .nextLabel = "下一页",
              .backLabel = "返回",
              .showBack  = true,
              .items     = {},
          })
      ) {}

    PagedSimpleForm& setPrevLabel(std::string label) {
        mState->prevLabel = std::move(label);
        return *this;
    }

    PagedSimpleForm& setNextLabel(std::string label) {
        mState->nextLabel = std::move(label);
        return *this;
    }

    PagedSimpleForm& setBackLabel(std::string label) {
        mState->backLabel = std::move(label);
        return *this;
    }

    PagedSimpleForm& setShowBack(bool show) {
        mState->showBack = show;
        return *this;
    }

    PagedSimpleForm& addItem(std::string label, std::function<void(Player&)> onClick, std::string iconPath = {}) {
        mState->items.push_back(
            Item{
                .label    = std::move(label),
                .iconPath = std::move(iconPath),
                .onClick  = std::move(onClick),
            }
        );
        return *this;
    }

    void sendTo(Player& player, size_t page = 0) const { sendPage(mState, player, page); }

private:
    struct State {
        std::string       formId;
        std::string       title;
        std::string       content;
        size_t            pageSize = kDefaultPageSize;
        std::string       prevLabel;
        std::string       nextLabel;
        std::string       backLabel;
        bool              showBack = true;
        std::vector<Item> items;
    };

    static void sendPage(std::shared_ptr<State const> state, Player& player, size_t page) {
        if (!state) {
            return;
        }

        size_t const pageSize   = state->pageSize == 0 ? kDefaultPageSize : state->pageSize;
        size_t const itemCount  = state->items.size();
        size_t const totalPages = std::max<size_t>(1, (itemCount + pageSize - 1) / pageSize);
        if (page >= totalPages) {
            page = totalPages - 1;
        }

        size_t const startIdx = page * pageSize;
        size_t const endIdx   = std::min<size_t>(startIdx + pageSize, itemCount);
        size_t const count    = endIdx - startIdx;
        bool const   hasPrev  = page > 0;
        bool const   hasNext  = page + 1 < totalPages;
        bool const   showBack = state->showBack;

        std::string pageTitle = state->title;
        if (totalPages > 1) {
            pageTitle += " (" + std::to_string(page + 1) + "/" + std::to_string(totalPages) + ")";
        }

        ll::form::SimpleForm form{formatTitle(state->formId, pageTitle), state->content};
        for (size_t i = startIdx; i < endIdx; ++i) {
            auto const& item = state->items[i];
            if (!item.iconPath.empty()) {
                bool const isUrl = item.iconPath.starts_with("http://") || item.iconPath.starts_with("https://");
                form.appendButton(item.label, item.iconPath, isUrl ? "url" : "path");
            } else {
                form.appendButton(item.label);
            }
        }

        if (hasPrev) {
            form.appendButton(state->prevLabel);
        }
        if (hasNext) {
            form.appendButton(state->nextLabel);
        }
        if (showBack) {
            form.appendButton(state->backLabel);
        }

        form.sendTo(
            player,
            [state = std::move(state), page, startIdx, count, hasPrev, hasNext, showBack](
                Player&                    p,
                int                        selected,
                ll::form::FormCancelReason reason
            ) {
                if (reason.has_value() || selected < 0) {
                    return;
                }
                auto const idx = static_cast<size_t>(selected);
                if (idx < count) {
                    auto const& item = state->items[startIdx + idx];
                    if (item.onClick) {
                        try {
                            item.onClick(p);
                        } catch (...) {}
                    }
                    return;
                }

                size_t cursor = count;
                if (hasPrev) {
                    if (idx == cursor) {
                        sendPage(state, p, page - 1);
                        return;
                    }
                    ++cursor;
                }
                if (hasNext) {
                    if (idx == cursor) {
                        sendPage(state, p, page + 1);
                        return;
                    }
                    ++cursor;
                }
                if (showBack && idx == cursor) {
                    try {
                        static_cast<void>(sks::core::uiHub().popAndOpenNav(p.getXuid()));
                    } catch (...) {}
                }
            }
        );
    }

    std::shared_ptr<State> mState;
};

} // namespace sks::ui
