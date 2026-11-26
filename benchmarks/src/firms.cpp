module;

#include <benchmark/benchmark.h>

module benchmarks;
import aliases;
import entt;
import EcsContext;
import Economy;
import std;

namespace {

    void BenchmarkConfigure(entt::registry &registry, const std::size_t firmBatchesCount) {
        ee_ecs::Linker linker(registry);

        ee::ResourceLayout sharedLayout {3, 4};
        std::vector<ee_economy::FirmDefinition> firmDefsList;
        firmDefsList.resize(255);
        for (std::size_t i = 0; i < firmDefsList.size(); i++) {
            firmDefsList[i] = {
                .tag = {.tag = static_cast<std::uint32_t>(i)},
                .productionRecipe = {.tag = 100},
                .storageCapacity = 1
            };
        }

        ee_ecs::Configurator configurator;
        configurator
            .Setup(registry)
            .RegisterLinker(linker)
            .AddTagTable<ee_economy::ResourceTable>()
                .PopulateTagTable<ee_economy::ResourceTable>({
                    { .tag = {.tag = 101}, .size = 0 },
                    { .tag = {.tag = 102}, .size = 0 },
                    { .tag = {.tag = 201}, .size = 0 },
                    { .tag = {.tag = 301}, .size = 0 },
                    { .tag = {.tag = 302}, .size = 0 }
                })
            .AddTagTable<ee_economy::ProductionRecipeTable>()
                .PopulateTagTable<ee_economy::ProductionRecipeTable>({
                    {
                        .tag = {.tag = 100},
                        .in = {
                            {.resource = {.tag = 101}, .count = 2},
                            {.resource = {.tag = 102}, .count = 1}
                        },
                        .out = {
                            {.resource = {.tag = 201}, .count = 3}
                        }
                    }
                })
            .AddTagTable<ee_economy::FirmDefinitionTable>(registry, sharedLayout)
                .PopulateTagTable<ee_economy::FirmDefinitionTable>(std::move(firmDefsList))
                .WarmUpGroup<ee_economy::FirmDefComponent>()
            .Build();

        registry.ctx().emplace<ee_economy::StoragePools>(
            registry.ctx().get<ee_economy::FirmDefinitionTable>()
        );
        registry.ctx().emplace<ee_ecs::RegionIndex>();

        configurator
            .PopulateEntities(firmBatchesCount,
                [&registry, i=std::size_t{0}](const entt::entity entity) mutable  {
                    const ee_economy::FirmDefinitionTable &firmDefsTable =
                        registry.ctx().get<ee_economy::FirmDefinitionTable>();
                    ee_economy::StoragePools &storagePools =
                        registry.ctx().get<ee_economy::StoragePools>();

                    const std::size_t firmDefId = i++ % firmDefsTable.getSize();
                    const ee::StorageSlot storageSlot = storagePools[firmDefId].Allocate();
                    const ee_economy::ProductionRecipe &production = firmDefsTable.getProduction(firmDefId);

                    registry.emplace<ee_economy::FirmDefComponent>(entity, ee_economy::FirmDefComponent{
                        .id = static_cast<std::uint8_t>(firmDefId)
                    }
                );
                registry.emplace<ee_economy::FirmBatchComponent>(entity, ee_economy::FirmBatchComponent{
                    .count = 15'000,
                    .storageSlot = storageSlot
                });

                storagePools[firmDefId].SetResource(
                    storageSlot,
                    production.in[0].resource.layoutIndex,
                    0,
                    std::numeric_limits<ee::ResourceAmount>::max()
                );
                storagePools[firmDefId].SetResource(
                    storageSlot,
                    production.in[1].resource.layoutIndex,
                    0,
                    std::numeric_limits<ee::ResourceAmount>::max()
                );
            })
            .Build();
    }

    void BenchmarkFirmsProduce(benchmark::State& state) {
        const std::size_t firmBatchesCount = state.range(0);
        entt::registry registry;
        BenchmarkConfigure(registry, firmBatchesCount);

        for ([[maybe_unused]] benchmark::State::StateIterator::Value iteration : state) {
            ee_economy::systems::FirmsProduce(registry);
            benchmark::ClobberMemory();
        }

        state.SetItemsProcessed(state.iterations() * firmBatchesCount);
    }

}

BENCHMARK(BenchmarkFirmsProduce)
    ->RangeMultiplier(4)
    ->Range(64, 1 << 20)
    ->Unit(benchmark::kMicrosecond)
    ->UseRealTime();
