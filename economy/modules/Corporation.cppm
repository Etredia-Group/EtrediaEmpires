export module Economy:Corporation;
import :Firm;
import entt;
import aliases;
import std;

export namespace ee_economy {

    using FirmIndex = std::uint64_t;
    struct FirmIndexHash {
        std::size_t operator()(FirmIndex x) const noexcept;
    };
    constexpr FirmIndex GetFirmIndex(ee::RegionId region, ee::Id definition) noexcept;
    using Firms = entt::dense_map<FirmIndex, entt::entity, FirmIndexHash>;

}

// ECS Components

export namespace ee_economy {

    struct Corporation {
        Firms firms; // Use GetFirmIndex
    };

}

// ECS Component operations

export namespace ee_economy {

    entt::entity CreateCorporation(entt::registry &registry);
    entt::entity AddFirms(
        entt::registry &registry,
        entt::entity corporation,
        ee::RegionId region,
        ee::Id firmsDef,
        FirmBatchComponent firmsData
    );
    void DestroyFirms(entt::registry &registry, entt::entity firmsBatch);

}