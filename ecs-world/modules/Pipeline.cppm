export module Ecs:Pipeline;
import entt;
import EcsContext;
import Economy;

export namespace ee_ecs {

    struct PipelineContext {
        ee_economy::Database economy;
        // Save data
    };

    class Pipeline {
    public:
        explicit Pipeline(PipelineContext &&context);
        void Init();

        void Tick();

        entt::registry& getRegistry() noexcept { return registry; }

    private:
        PipelineContext context;
        entt::registry registry;
        Linker linker;

        void RegisterContext();
    };

}