import Server;
import utils;

int main(const int argc, char **argv) {
    Logger::Init(L"/P7.Sink=Console");
    Logger::RegisterThread(L"Main Server");

    ee_network::Server server({.port = 7777});
    server.Start();

    server.isRunning.wait(false);

    Logger::UnregisterThread();
    Logger::Release();

    return 0;
}