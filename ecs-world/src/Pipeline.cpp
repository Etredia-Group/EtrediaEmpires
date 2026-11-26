module Ecs;
import aliases;
import utils;
import std;

ee_ecs::Pipeline::Pipeline(PipelineContext &&context) :
    context(std::move(context)),
    linker(registry) {}

void ee_ecs::Pipeline::Init() {
    RegisterContext();
}

void ee_ecs::Pipeline::Tick() {

    ee_economy::systems::FirmsProduce(registry);

}

void ee_ecs::Pipeline::RegisterContext() {
    LOG(INFO, L"Initializing ECS registry context.");

    const ee::ResourceLayout sharedResources {}; //TODO
    Configurator configurator;
    configurator
        .Setup(registry)
        .RegisterLinker(linker)
    // Economy config
        .AddTagTable<ee_economy::ResourceTable>()
            .PopulateTagTable<ee_economy::ResourceTable>(std::move(context.economy.resources))
        .AddTagTable<ee_economy::ProductionRecipeTable>()
            .PopulateTagTable<ee_economy::ProductionRecipeTable>(std::move(context.economy.recipes))
        .AddTagTable<ee_economy::FirmDefinitionTable>(registry, sharedResources)
            .PopulateTagTable<ee_economy::FirmDefinitionTable>(std::move(context.economy.firms))
            .WarmUpGroup<ee_economy::FirmDefinitionTable>()
    //
        .Build();

    LOG(INFO, L"Initializing data cache.");
    registry.ctx().emplace<ee_economy::StoragePools>(registry.ctx().get<ee_economy::FirmDefinitionTable>());
    registry.ctx().emplace<RegionIndex>();

    LOG(INFO, L"ECS registry context is ready.");
}
