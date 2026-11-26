module Server;


ee_network::Server::Server(const ServerConfig &config) :
    ThreadedWorker(L"Server", 0, 0, config.tickrate),
    ecs(std::move(ee_ecs::PipelineContext{})) {
    lobby.Create(config.port);
}

void ee_network::Server::Update() {
    lobby.Tick();
}

void ee_network::Server::Release() {

}
