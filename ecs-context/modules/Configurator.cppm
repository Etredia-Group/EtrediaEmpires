module;

#include <cassert>

export module EcsContext:Configurator;
import :TagTable;
import :Linker;
import :SystemContext;
import aliases;
import utils;
import entt;
import std;

namespace ee_ecs {

    enum class PendingStage {
        NONE,

        INIT_TAGTABLES,
        LINK,
        POPULATE_TAGTABLES,
        POPULATE_ENTITIES,
        WARM_UP_GROUPS,

        COUNT
    };

    using PendingAction = std::move_only_function<void()>;
    struct PendingEntry {
        PendingStage stage;
        PendingAction action;
    };

}

export namespace ee_ecs {

    class Configurator {
    public:
        Configurator& Setup(entt::registry &registry) { this->registry = &registry; return *this; }
        Configurator& RegisterLinker(Linker &linker) { this->linker = &linker; return *this; }

        template <ITagTable TTable, typename... Args> Configurator& AddTagTable(Args &&... args) {
            assert(registry != nullptr);
            assert(linker != nullptr);
            pendings.push_back(PendingEntry{
                .stage = PendingStage::INIT_TAGTABLES,
                .action = MakeDeferredEmplace<TTable>(std::forward<Args>(args)...)
            });
            pendings.push_back(PendingEntry{
                .stage = PendingStage::LINK,
                .action = [&] {
                    linker->Link(registry->ctx().get<TTable>());
                }
            });

            return *this;
        }

        template <ITagTable TTable>
        Configurator& PopulateTagTable(std::vector<typename TTable::DefinitionType> &&definitinos) {
            assert(registry != nullptr);
            pendings.push_back(PendingEntry{
                .stage = PendingStage::POPULATE_TAGTABLES,
                .action = [&] {
                    registry->ctx().get<TTable>().Add(std::move(definitinos));
                }
            });

            return *this;
        }

        Configurator& PopulateEntities(
            const std::size_t count,
            std::move_only_function<void(entt::entity entity)> callback = [](entt::entity){}
        ) {
            assert(registry != nullptr);
            pendings.push_back(PendingEntry{
                .stage = PendingStage::POPULATE_ENTITIES,
                .action = [&] {
                    for (std::size_t i = 0; i < count; i++) {
                        const entt::entity entity = registry->create();
                        callback(entity);
                    }
                }
            });

            return *this;
        }

        template <typename TComponent> Configurator& WarmUpGroup() {
            assert(registry != nullptr);
            pendings.push_back(PendingEntry{
                .stage = PendingStage::WARM_UP_GROUPS,
                .action = [&] {
                    systems::FetchEntities<TComponent>(*registry);
                }
            });

            return *this;
        }

        void Build() {
            LOG(INFO, L"Initializing ECS registry.");

            LOG(INFO, L"Initializing tag tables.");
            BuildStage(PendingStage::INIT_TAGTABLES);
            BuildStage(PendingStage::POPULATE_TAGTABLES);
            LOG(INFO, L"Linking tag tables with runtime identifiers.");
            BuildStage(PendingStage::LINK);
            BuildStage(PendingStage::POPULATE_ENTITIES);
            BuildStage(PendingStage::WARM_UP_GROUPS);

            pendings.clear();
        }

    private:
        entt::registry *registry = nullptr;
        Linker *linker = nullptr;
        std::vector<PendingEntry> pendings;

        void BuildStage(const PendingStage stage) {
            for (PendingEntry &pending : pendings | std::views::filter(
                [&](const PendingEntry &entry) {return entry.stage == stage;}
            )) {
                pending.action();
            }
        }

        template <typename TType, typename... Args> PendingAction MakeDeferredEmplace(Args &&... args) {
            return [this, savedArgs = std::tuple<Args...>(std::forward<Args>(args)...)]() mutable {
                std::apply(
                    [this]<typename... UnpackedArgs>(UnpackedArgs &&... unpackedArgs) {
                        registry->ctx().emplace<TType>(std::forward<UnpackedArgs>(unpackedArgs)...);
                    },
                    std::move(savedArgs)
                );
            };
        }
    };

}