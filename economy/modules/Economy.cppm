export module Economy;
export import EcsContext;
export import :BaseComponents;
export import :Resources;
export import :Firm;
export import :StoragePool;
export import :Production;
export import :Corporation;

export namespace ee_economy {

    struct Database {
        ResourceList resources;
        ProductionRecipeList recipes;
        FirmList firms;
    };

}