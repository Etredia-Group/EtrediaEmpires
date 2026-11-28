export module Server;
import utils;
import Network;
import Ecs;
import std;

export namespace ee_network {

    struct ServerCommand : ee_utils::WorkerCommand {
        enum Type : std::uint8_t {
            NONE,

            //

            COMPLETED,
            _MAX
        };
    };

    struct ServerConfig {
        std::uint16_t port;
        std::chrono::nanoseconds tickrate = std::chrono::nanoseconds(16);
    };

    class Server final : public ee_utils::ThreadedWorker<
        ServerCommand,
        ee_utils::IdleBackoffMode::TICK_RATE,
        ee_utils::SPSC_QUEUE
    > {
    public:
        explicit Server(const ServerConfig &config);

    protected:
        void Update() override;
        void Release() override;

    private:
        LobbyServer lobby;
        ee_ecs::Pipeline ecs;
    };

}