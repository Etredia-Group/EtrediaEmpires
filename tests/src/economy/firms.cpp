module;

#include <gtest/gtest.h>

module tests;
import entt;
import aliases;
import EcsContext;
import Economy;
import std;

namespace {
    class EconomyFirm : public testing::Test {
    protected:
        entt::registry registry;

        ee::ResourceLayout sharedResources {6, 7};
        ee_economy::FirmDefinition firm_recipe_100 {
            .tag = {.tag = 0},
            .productionRecipe = {.tag = 100},
            .storageCapacity = 10
        };

        void SetUp() override {
            ee_ecs::Linker linker(registry);
            ee_ecs::Configurator configurator;
            configurator
                .Setup(registry)
                .RegisterLinker(linker)
                .AddTagTable<ee_economy::ResourceTable>()
                .PopulateTagTable<ee_economy::ResourceTable>({
                    {.tag = {.tag = 0}}, // padding for layout test
                    {.tag = {.tag = 1}}, // padding for layout test
                    {.tag = {.tag = 2}}, // padding for layout test
                    { .tag = {.tag = 101}, .size = 1 },
                    { .tag = {.tag = 102}, .size = 1 },
                    { .tag = {.tag = 201}, .size = 2 },
                    { .tag = {.tag = 301}, .size = 1 },
                    { .tag = {.tag = 302}, .size = 1 }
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
                .Build();
        }

        void TearDown() override {

        }
    };
}

TEST_F(EconomyFirm, CreateTable) {
    ee_economy::FirmDefinitionTable &table =
        registry.ctx().emplace<ee_economy::FirmDefinitionTable>(registry, sharedResources);
    table.Add({firm_recipe_100});

    ee_ecs::Linker linker(registry);
    linker.Link(table);

    // firm_recipe_0 must have layout:
    // [ 3.1 3.2 1.1 1.2 2.1] tags
    // [  6   7   3   4   5 ] ids
    // [  0   1   2   3   4 ] layout index

    const std::span<const ee::Id> layout = table.getResourceLayout(0);
    ASSERT_EQ(layout.size(), 5);
    EXPECT_EQ(layout[0], 6);
    EXPECT_EQ(layout[1], 7);
    EXPECT_EQ(layout[2], 3);
    EXPECT_EQ(layout[3], 4);
    EXPECT_EQ(layout[4], 5);

    const ee_economy::ProductionRecipe production = table.getProduction(0);
    EXPECT_EQ(production.tag.tag, registry.ctx().get<ee_economy::ProductionRecipeTable>().FindId(100));
    EXPECT_EQ(production.in[0].resource.layoutIndex, 2);
    EXPECT_EQ(production.in[1].resource.layoutIndex, 3);
    EXPECT_EQ(production.out[0].resource.layoutIndex, 4);
}

TEST_F(EconomyFirm, Merge) {
    ee_economy::FirmBatchComponent batch {
        .count = 100,
        .damage = 0.5f,
        .efficiency = 1.5f
    };
    constexpr ee_economy::FirmBatchComponent add {
        .count = 2,
        .damage = 1.0f,
        .efficiency = 0.5f
    };

    ee_economy::MergeFirmBatches(batch, add);
    EXPECT_EQ(batch.count, 102);
    EXPECT_NEAR(batch.damage, 0.5098f, 1e-4f);
    EXPECT_NEAR(batch.efficiency, 1.4804f, 1e-4f);
}

TEST_F(EconomyFirm, Produce) {
    ee_economy::FirmDefinitionTable &table =
        registry.ctx().emplace<ee_economy::FirmDefinitionTable>(registry, sharedResources);
    table.Add({firm_recipe_100});

    ee_ecs::Linker linker(registry);
    linker.Link(table);
    ee_economy::StoragePools &pools = registry.ctx().emplace<ee_economy::StoragePools>(table);
    ee_economy::StoragePool &storages = pools[0];
    const ee::StorageSlot storageSlot = storages.Allocate();
    const ee_economy::ProductionRecipe &production = table.getProduction(0);
    const std::span<const ee::ResourceAmount> resources = storages.getResources(storageSlot);

    ee_economy::FirmDefComponent def {.id = 0};
    ee_economy::FirmBatchComponent batch {
        .count = 15'000,
        .storageSlot = storageSlot
    };
    const entt::entity e = registry.create();
    registry.emplace<ee_economy::FirmDefComponent>(e, def);
    registry.emplace<ee_economy::FirmBatchComponent>(e, batch);

    // TEST: Limit by storage capacity
    // Production: -15'000
    storages.SetResource(storageSlot, production.in[0].resource.layoutIndex, 1, 30'000);
    // Production: -7'500
    storages.SetResource(storageSlot, production.in[1].resource.layoutIndex, 1, 12'000);
    // Production: +22'500
    storages.SetResource(storageSlot, production.out[0].resource.layoutIndex, 2, 42'750);

    ee_economy::systems::FirmsProduce(registry);
    ASSERT_EQ(resources.size(), 5);
    EXPECT_EQ(resources[0], 0);
    EXPECT_EQ(resources[1], 0);
    EXPECT_EQ(resources[2], 15'000);
    EXPECT_EQ(resources[3], 4'500);
    EXPECT_EQ(resources[4], 65'250);
    EXPECT_EQ(storages.getUsage(storageSlot), firm_recipe_100.storageCapacity * batch.count);

    // TEST: Limit by supply lack
    // Production: -12'000
    storages.SetResource(storageSlot, production.in[0].resource.layoutIndex, 1, 30'000);
    // Production: -6'000
    storages.SetResource(storageSlot, production.in[1].resource.layoutIndex, 1, 6'000);
    // Production: +18'000
    storages.SetResource(storageSlot, production.out[0].resource.layoutIndex, 2, 42'000);

    ee_economy::systems::FirmsProduce(registry);
    ASSERT_EQ(resources.size(), 5);
    EXPECT_EQ(resources[0], 0);
    EXPECT_EQ(resources[1], 0);
    EXPECT_EQ(resources[2], 18'000);
    EXPECT_EQ(resources[3], 0);
    EXPECT_EQ(resources[4], 60'000);
    EXPECT_EQ(storages.getUsage(storageSlot), 138'000);
}