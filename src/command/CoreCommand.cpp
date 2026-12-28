#include "command/CoreCommand.h"

#include "mod/SksCore.h"
#include "sks/core/Core.h"
#include "sks/core/PlaceholderService.h"
#include "ui/UiHub.h"

#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/mod/ModManagerRegistry.h"
#include "ll/api/service/ServiceManager.h"

#include "mc/server/commands/CommandOrigin.h"
#include "mc/server/commands/CommandOutput.h"
#include "mc/server/commands/CommandPermissionLevel.h"
#include "mc/server/commands/CommandRawText.h"
#include "mc/world/actor/player/Player.h"

#include "fmt/format.h"

#include <string>
#include <string_view>

namespace sks::core {

struct ServicesParam {
    std::string name;
};

struct PapiParseParam {
    CommandRawText text;
};

namespace {

std::string formatI18n1(std::string_view tmpl, std::string const& arg) {
    try {
        return fmt::vformat(tmpl, fmt::make_format_args(arg));
    } catch (...) {
        return std::string{tmpl} + " (" + arg + ")";
    }
}

std::string modVersionString(ll::mod::Mod const& mod) {
    auto const& ver = mod.getManifest().version;
    return ver ? ver->to_string() : std::string{"0.0.0"};
}

} // namespace

void registerCoreCommands() {
    auto& core      = SksCore::getInstance();
    auto& registrar = ll::command::CommandRegistrar::getServerInstance();
    auto& cmd       = registrar.getOrCreateCommand(
        "sks",
        core.translate("sks.cmd.description"),
        CommandPermissionLevel::Any
    );

    // /sks — open unified hub menu
    cmd.overload().execute([](CommandOrigin const& origin, CommandOutput& output) {
        auto&      self   = SksCore::getInstance();
        auto const locale = origin.getLocaleCode();
        if (origin.getOriginType() != CommandOriginType::Player) {
            output.error(self.translate("sks.cmd.player_only", locale));
            return;
        }
        auto* entity = origin.getEntity();
        if (entity == nullptr) {
            output.error(self.translate("sks.cmd.player_only", locale));
            return;
        }
        auto* player = static_cast<Player*>(entity);
        if (player->isSimulated()) {
            return;
        }
        uiHub().clearNav(player->getXuid());
        openHubMainMenu(*player, 0);
    });

    // /sks version
    cmd.overload().text("version").execute([](CommandOrigin const& origin, CommandOutput& output) {
        auto&      self   = SksCore::getInstance();
        auto const locale = origin.getLocaleCode();
        output.success(self.translate("sks.cmd.version.header", locale));

        bool foundCore = false;
        for (auto const& mod : ll::mod::ModManagerRegistry::getInstance().mods()) {
            auto const& name = mod.getName();
            if (!name.starts_with("SKS-")) {
                continue;
            }
            if (name == "SKS-Core") {
                foundCore = true;
            }
            output.success("§7- §f{} §av{}", name, modVersionString(mod));
        }
        if (!foundCore) {
            output.success("§7- §fSKS-Core §av{}", modVersionString(self.getSelf()));
        }
    });

    // /sks services
    cmd.overload().text("services").execute([](CommandOrigin const& origin, CommandOutput& output) {
        auto&      self   = SksCore::getInstance();
        auto const locale = origin.getLocaleCode();
        if (origin.getPermissionsLevel() < CommandPermissionLevel::GameDirectors) {
            output.error(self.translate("sks.cmd.services.no_permission", locale));
            return;
        }
        auto& mgr = ll::service::ServiceManager::getInstance();

        output.success(self.translate("sks.cmd.services.header", locale));
        output.success(self.translate("sks.cmd.services.core_line", locale));

        auto const names     = self.trackedServiceNames();
        bool       anyActive = false;
        for (auto const& name : names) {
            auto const entries = mgr.queryServices(name);
            if (entries.empty()) {
                self.pruneTrackedServiceName(name);
                continue;
            }
            anyActive = true;
            for (auto const& entry : entries) {
                output.success("§7- §f{} §a(v{}) §8[{}]", entry.name, entry.version, entry.modName);
            }
        }
        if (!anyActive) {
            output.success(self.translate("sks.cmd.services.dynamic_empty", locale));
        }
    });

    // /sks services <name>
    cmd.overload<ServicesParam>()
        .text("services")
        .required("name")
        .execute([](CommandOrigin const& origin, CommandOutput& output, ServicesParam const& params) {
            auto&      self   = SksCore::getInstance();
            auto const locale = origin.getLocaleCode();
            if (origin.getPermissionsLevel() < CommandPermissionLevel::GameDirectors) {
                output.error(self.translate("sks.cmd.services.no_permission", locale));
                return;
            }
            auto const entries = ll::service::ServiceManager::getInstance().queryServices(params.name);
            if (entries.empty()) {
                output.error(formatI18n1(self.translate("sks.cmd.services.not_found", locale), params.name));
                return;
            }
            output.success(self.translate("sks.cmd.services.header", locale));
            for (auto const& entry : entries) {
                output.success("§7- §f{} §a(v{}) §8[{}]", entry.name, entry.version, entry.modName);
            }
        });

    // /sks reload
    cmd.overload().text("reload").execute([](CommandOrigin const& origin, CommandOutput& output) {
        auto&      self   = SksCore::getInstance();
        auto const locale = origin.getLocaleCode();
        if (origin.getPermissionsLevel() < CommandPermissionLevel::GameDirectors) {
            output.error(self.translate("sks.cmd.reload.no_permission", locale));
            return;
        }

        auto const result = self.reload();
        if (!result.ok) {
            output.error(formatI18n1(self.translate("sks.cmd.reload.failed", locale), result.error));
            return;
        }

        if (result.dbPathChangeIgnored) {
            output.success(self.translate("sks.cmd.reload.db_path_ignored", locale));
        }
        output.success(self.translate("sks.cmd.reload.success", locale));
    });

    auto& papiCmd = registrar.getOrCreateCommand(
        "papi",
        core.translate("sks.cmd.papi.description"),
        CommandPermissionLevel::GameDirectors
    );

    // /papi list
    papiCmd.overload().text("list").execute([](CommandOrigin const& origin, CommandOutput& output) {
        auto&      self   = SksCore::getInstance();
        auto const locale = origin.getLocaleCode();
        if (origin.getPermissionsLevel() < CommandPermissionLevel::GameDirectors) {
            output.error(self.translate("sks.cmd.papi.no_permission", locale));
            return;
        }

        auto const keys = placeholder().getRegisteredKeys();
        if (keys.empty()) {
            output.success(self.translate("sks.cmd.papi.list.empty", locale));
            return;
        }

        output.success(self.translate("sks.cmd.papi.list.header", locale));
        for (auto const& key : keys) {
            auto const owner = placeholder().getPlaceholderOwner(key);
            output.success("§7- §f{} §8[{}]", key, owner);
        }
    });

    // /papi parse <text>
    papiCmd.overload<PapiParseParam>()
        .text("parse")
        .required("text")
        .execute([](CommandOrigin const& origin, CommandOutput& output, PapiParseParam const& params) {
            auto&      self   = SksCore::getInstance();
            auto const locale = origin.getLocaleCode();
            if (origin.getPermissionsLevel() < CommandPermissionLevel::GameDirectors) {
                output.error(self.translate("sks.cmd.papi.no_permission", locale));
                return;
            }

            std::string playerXuid;
            if (origin.getOriginType() == CommandOriginType::Player) {
                if (auto* entity = origin.getEntity(); entity != nullptr) {
                    auto* player = static_cast<Player*>(entity);
                    if (!player->isSimulated()) {
                        playerXuid = player->getXuid();
                    }
                }
            }

            auto const resolved = placeholder().resolve(params.text.mText, playerXuid);
            output.success(formatI18n1(self.translate("sks.cmd.papi.parse.result", locale), resolved));
        });
}

} // namespace sks::core
