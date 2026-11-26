module;

#include <gtest/gtest.h>

module tests;
import aliases;
import entt;
import Economy;
import std;

namespace {

    class EconomyCorporation : public testing::Test {
    protected:
        entt::registry registry;

        void SetUp() override {
            ee_ecs::Linker linker(registry);
            ee::ResourceLayout sharedResources;
            ee_ecs::Configurator configurator;
            configurator
                .Setup(registry)
                .RegisterLinker(linker)
                .AddTagTable<ee_economy::ResourceTable>()
                .PopulateTagTable<ee_economy::ResourceTable>({
                    { .tag = {.tag = 101}, .size = 0 },
                    { .tag = {.tag = 102}, .size = 0 },
                    { .tag = {.tag = 201}, .size = 0 },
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
                .AddTagTable<ee_economy::FirmDefinitionTable>(registry, sharedResources)
                .PopulateTagTable<ee_economy::FirmDefinitionTable>({
                    {
                        .tag = {.tag = 100},
                        .productionRecipe = {.tag = 100},
                        .storageCapacity = 10
                    },
                    {
                        .tag = {.tag = 200},
                        .productionRecipe = {.tag = 100},
                        .storageCapacity = 10
                    },
                    {
                        .tag = {.tag = 300},
                        .productionRecipe = {.tag = 100},
                        .storageCapacity = 10
                    },
                    {
                        .tag = {.tag = 400},
                        .productionRecipe = {.tag = 100},
                        .storageCapacity = 10
                    },
                    {
                        .tag = {.tag = 500},
                        .productionRecipe = {.tag = 100},
                        .storageCapacity = 10
                    },
                })
                .Build();
            registry.ctx().emplace<ee_economy::StoragePools>(
                registry.ctx().get<ee_economy::FirmDefinitionTable>()
            );
            registry.ctx().emplace<ee_ecs::RegionIndex>();
        }

        void TearDown() override {

        }

        // ReSharper disable CppPassValueParameterByConstReference
        struct ExpectedFirmsBatch {
            const ee_economy::FirmDefComponent def;
            const ee_economy::FirmBatchComponent data;
            const ee_economy::OwnerCorpoComponent owner;
            const ee_ecs::OnRegionComponent region;
        };
        void ExpectBatch(const entt::entity batch, const ExpectedFirmsBatch expected) {
            const ee_economy::FirmDefComponent &firmsDef = registry.get<ee_economy::FirmDefComponent>(batch);
            const ee_economy::FirmBatchComponent &firmsBatch = registry.get<ee_economy::FirmBatchComponent>(batch);
            const ee_economy::OwnerCorpoComponent &firmsCorpo = registry.get<ee_economy::OwnerCorpoComponent>(batch);
            const ee_ecs::OnRegionComponent &firmsRegion = registry.get<ee_ecs::OnRegionComponent>(batch);

            EXPECT_EQ(firmsDef.id, expected.def.id);
            EXPECT_EQ(firmsBatch.count, expected.data.count);
            EXPECT_EQ(firmsBatch.damage, expected.data.damage);
            EXPECT_EQ(firmsBatch.efficiency, expected.data.efficiency);
            EXPECT_NE(firmsBatch.storageSlot, ee::STORAGE_SLOT_INVALID);
            EXPECT_EQ(firmsCorpo.entity, expected.owner.entity);
            EXPECT_EQ(firmsRegion.id, expected.region.id);

            const ee_economy::StoragePool &storages = registry.ctx().get<ee_economy::StoragePools>()[firmsDef.id];
            EXPECT_NO_FATAL_FAILURE(storages.getResources(firmsBatch.storageSlot));

            const std::span<const entt::entity> entitiesInRegion =
                registry.ctx().get<ee_ecs::RegionIndex>().Get(expected.region.id);
            EXPECT_TRUE(std::ranges::contains(entitiesInRegion, batch));
        }

        void ExpectCorporationFirms(
            const entt::entity corporation,
            const ee_economy::FirmIndex index,
            const entt::entity expected
        ) {
            const ee_economy::Corporation &data = registry.get<ee_economy::Corporation>(corporation);
            EXPECT_EQ(data.firms.at(index), expected);
        }
        // ReSharper restore CppPassValueParameterByConstReference
    };

}

TEST_F(EconomyCorporation, AddDestroyFirms) {
    // Create corpo
    const entt::entity corporationEntity = ee_economy::CreateCorporation(registry);

    // Add new firms
    const ee::Id firmsDefId = registry.ctx().get<ee_economy::FirmDefinitionTable>().getSize() - 1;
    const entt::entity firmsBatchEntity = ee_economy::AddFirms(
        registry,
        corporationEntity,
        123,
        firmsDefId,
{.count = 15'000}
    );

    // Add different firms in same region
    const ee::Id firmsDefId2 = registry.ctx().get<ee_economy::FirmDefinitionTable>().getSize() - 2;
    const entt::entity firmsBatchEntity2 = ee_economy::AddFirms(
        registry,
        corporationEntity,
        123,
        firmsDefId2,
        {.count = 15'000}
    );

    // Add same firms in different region
    const entt::entity firmsBatchEntity3 = ee_economy::AddFirms(
        registry,
        corporationEntity,
        456,
        firmsDefId,
        {.count = 15'000}
    );

    {
        SCOPED_TRACE("Different batches, same region. First batch.");
        ExpectCorporationFirms(corporationEntity,
            ee_economy::GetFirmIndex(123, firmsDefId), firmsBatchEntity
        );
        ExpectBatch(firmsBatchEntity, {
            .def = { .id = static_cast<std::uint8_t>(firmsDefId) },
            .data = { .count = 15'000 },
            .owner = { .entity = corporationEntity },
            .region = { .id = 123 }
        });
    }

    {
        SCOPED_TRACE("Different batches, same region. Second batch.");
        ExpectCorporationFirms(corporationEntity,
            ee_economy::GetFirmIndex(123, firmsDefId2), firmsBatchEntity2
        );
        ExpectBatch(firmsBatchEntity2, {
            .def = { .id = static_cast<std::uint8_t>(firmsDefId2) },
            .data = { .count = 15'000 },
            .owner = { .entity = corporationEntity },
            .region = { .id = 123 }
        });
    }

    {
        SCOPED_TRACE("Same batches, different region. Third batch.");
        ExpectCorporationFirms(corporationEntity,
            ee_economy::GetFirmIndex(456, firmsDefId), firmsBatchEntity3
        );
        ExpectBatch(firmsBatchEntity3, {
            .def = { .id = static_cast<std::uint8_t>(firmsDefId) },
            .data = { .count = 15'000 },
            .owner = { .entity = corporationEntity },
            .region = { .id = 456 }
        });
    }

    // Add new batch of same firms in same region (expect merge)
    {
        SCOPED_TRACE("Same batches, same region. First batch.");
        const entt::entity firmsBatchEntity4 = ee_economy::AddFirms(
            registry,
            corporationEntity,
            123,
            firmsDefId,
            {.count = 500}
        );
        EXPECT_EQ(firmsBatchEntity4, firmsBatchEntity);
        ExpectBatch(firmsBatchEntity4, {
            .def = { .id = static_cast<std::uint8_t>(firmsDefId) },
            .data = { .count = 15'500 },
            .owner = { .entity = corporationEntity },
            .region = { .id = 123 }
        });
    }

    // Destroy firms
    const ee::StorageSlot storageSlot = registry.get<ee_economy::FirmBatchComponent>(firmsBatchEntity).storageSlot;
    ee_economy::DestroyFirms(registry, firmsBatchEntity);
    EXPECT_FALSE(registry.valid(firmsBatchEntity));
    EXPECT_EQ(registry.ctx().get<ee_ecs::RegionIndex>().Get(123).size(), 1);
    EXPECT_EQ(storageSlot, registry.ctx().get<ee_economy::StoragePools>()[firmsDefId].Allocate());
    EXPECT_FALSE(registry.get<ee_economy::Corporation>(corporationEntity).firms.contains(
        ee_economy::GetFirmIndex(123, firmsDefId)
    ));
}