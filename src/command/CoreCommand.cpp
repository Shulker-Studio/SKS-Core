#include "command/CoreCommand.h"

#include "mod/SksCore.h"

#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"

#include "mc/server/commands/CommandOrigin.h"
#include "mc/server/commands/CommandOutput.h"
#include "mc/server/commands/CommandPermissionLevel.h"

#include "fmt/format.h"

namespace sks::core {

void registerCoreCommands() {
    auto& core = SksCore::getInstance();
    auto& cmd  = ll::command::CommandRegistrar::getServerInstance()
                    .getOrCreateCommand("sks", core.translate("sks.cmd.description"), CommandPermissionLevel::Any);

    cmd.overload().text("reload").execute([](CommandOrigin const& origin, CommandOutput& output) {
        auto&      self   = SksCore::getInstance();
        auto const locale = origin.getLocaleCode();
        if (origin.getPermissionsLevel() < CommandPermissionLevel::GameDirectors) {
            output.error(self.translate("sks.cmd.reload.no_permission", locale));
            return;
        }

        auto const result = self.reload();
        if (!result.ok) {
            auto const  tmpl = self.translate("sks.cmd.reload.failed", locale);
            std::string formatted;
            try {
                formatted = fmt::vformat(tmpl, fmt::make_format_args(result.error));
            } catch (...) {
                formatted = tmpl + " (" + result.error + ")";
            }
            output.error(formatted);
            return;
        }

        if (result.dbPathChangeIgnored) {
            output.success(self.translate("sks.cmd.reload.db_path_ignored", locale));
        }
        output.success(self.translate("sks.cmd.reload.success", locale));
    });
}

} // namespace sks::core
