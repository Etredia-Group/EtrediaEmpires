module;

#include <ee_utils/architecture.hpp>

export module utils:worker;
import :queues;
import :logger;
import std;

export namespace ee_utils {
    struct WorkerCommand {
        std::uint8_t type = 0;
    };
    template <typename T> concept IWorkerCommand = std::is_base_of_v<WorkerCommand, T>;

    enum CommandQueueMode {
        LOCKED_QUEUE, // Slowest. Allows multiple producers, guarantees order.
        SPSC_QUEUE, // Fastest. Allows only single producer.
        CONCURRENT_QUEUE // Faster than Locked but mixes order of commands from different producers.
    };
    template <CommandQueueMode mode, typename TElement> using CommandQueue = decltype([] {
        if constexpr (mode == LOCKED_QUEUE) {
            return std::type_identity<LockedQueue<TElement>>{};
        }
        else if constexpr (mode == SPSC_QUEUE) {
            return std::type_identity<moodycamel::ReaderWriterQueue<TElement>>{};
        }
        else if constexpr (mode == CONCURRENT_QUEUE) {
            return std::type_identity<moodycamel::ConcurrentQueue<TElement>>{};
        }
    });

    template <IWorkerCommand TCommand, bool IdleDetection = false, CommandQueueMode QueueMode = LOCKED_QUEUE>
    class Worker {
    public:
        virtual ~Worker() = default;

        virtual void Request(const TCommand& command) {
            commands.try_enqueue(command); //TODO: filled queue case
        }

        void Request(const std::uint8_t type) {
            Request(TCommand{.type = type});
        }

        void ProcessQueue(TCommand &buffer) requires (!IdleDetection) {
            while (this->commands.try_dequeue(buffer)) {
                ProcessCommand(buffer);
            }
        }

        std::uint32_t ProcessQueue(TCommand &buffer) requires (IdleDetection) {
            thread_local std::uint32_t idleCounter = 0;
            if (!this->commands.try_dequeue(buffer)) {
                idleCounter++;
                return idleCounter;
            }
            idleCounter = 0;

            do {
                ProcessCommand(buffer);
            }
            while (this->commands.try_dequeue(buffer));

            return 0;
        }

    protected:
        static constexpr std::size_t MAX_CMD_TYPE_ID = TCommand::_MAX;
        const std::size_t CAPACITY;

        std::array<std::move_only_function<void(TCommand& command)>, MAX_CMD_TYPE_ID> commandsMapping;
        CommandQueue<QueueMode, TCommand> commands;

        explicit Worker(const std::size_t capacity = 512) : CAPACITY(capacity) {};

        void ProcessCommand(TCommand &command) {
            if (command.type > MAX_CMD_TYPE_ID || !commandsMapping[command.type]) {
                LOG(WARNING, L"Unhandled command. Type id: %d", command.type);
                command.type = MAX_CMD_TYPE_ID;
                return;
            }

            commandsMapping[command.type](command);
        }
    };

    class ThreadedWorkerBase {
    public:
        std::atomic<bool> isRunning;

        virtual ~ThreadedWorkerBase() {}

        void Start() {
            if (isRunning.load()) {
                LOG(CRITICAL, L"Thread can be started only once before stop");
                throw std::logic_error("Thread can be started only once before stop");
            }

            isRunning.store(true);
            thread = std::jthread([this](std::stop_token stop) {
                this->stoken = &stop;
                Threading();
            });
        }

        void Shutdown() {
            if (!thread.joinable()) {
                LOG(WARNING, L"Tried to shutdown stopped thread");
                return;
            }
            thread.request_stop();
            thread.join();
        }

    protected:
        std::stop_token *stoken{};
        std::jthread thread;

        virtual void Threading() = 0;
    };

    template <typename T> concept IThreadedWorker = std::is_base_of_v<ThreadedWorkerBase, T>;

    enum class IdleBackoffMode : std::uint8_t {
        DISABLED, // Use for real-time hot update loop.
        YIELD, // Use for low-latency workers.
        YIELD_LIMITED, // Use for hot commands processing. No update loop.
        TICK_RATE, // Use for fixed tick rate.
        WAKE_ON_REQUEST // Use for cold tasks. No update loop.
    };

    template <IWorkerCommand TCommand, IdleBackoffMode IdleBackoff, CommandQueueMode QueueMode>
    using IThreadedWorkerBase = Worker<
        TCommand,
        (IdleBackoff == IdleBackoffMode::YIELD || IdleBackoff == IdleBackoffMode::YIELD_LIMITED),
        QueueMode
    >;

    template <
        IWorkerCommand TCommand,
        IdleBackoffMode IdleBackoffMode = IdleBackoffMode::DISABLED,
        CommandQueueMode QueueMode = LOCKED_QUEUE
    >
    class ThreadedWorker :
        public IThreadedWorkerBase<TCommand, IdleBackoffMode, QueueMode>,
        public ThreadedWorkerBase {
    public:
        using IThreadedWorkerBase<TCommand, IdleBackoffMode, QueueMode>::Request;
        static constexpr bool CAN_SLEEP =
            IdleBackoffMode == IdleBackoffMode::YIELD_LIMITED ||
            IdleBackoffMode == IdleBackoffMode::WAKE_ON_REQUEST;

        void Wake() {
            if constexpr (!CAN_SLEEP) return;
            wakeSignal.fetch_add(1, std::memory_order_release);
            wakeSignal.notify_one();
        }

        void Request(const TCommand& command) override {
            IThreadedWorkerBase<TCommand, IdleBackoffMode, QueueMode>::Request(command);
            Wake();
        }

    protected:
        const wchar_t *threadName;

        explicit ThreadedWorker(
            const wchar_t *threadName,
            const std::uint32_t spinIdleLimit = 0,
            const std::uint32_t yieldIdleLimit = 0,
            const std::chrono::nanoseconds tickPeriod = std::chrono::milliseconds(16)
        ) : threadName(threadName),
            spinIdleLimit(spinIdleLimit),
            yieldIdleLimit(std::max(spinIdleLimit, yieldIdleLimit)),
            tickPeriod(tickPeriod) {}

        void Threading() override {
            Logger::RegisterThread(threadName);
            LOG(INFO, L"Thread started");

            Loop();

            ReleaseStop();
        }

        void Loop() {
            std::stop_callback wakeOnStop(*stoken, [this] {
                if constexpr (IdleBackoffMode == IdleBackoffMode::WAKE_ON_REQUEST) this->Wake();
            });
            TCommand commandBuffer{};
            auto nextTick = std::chrono::steady_clock::now();

            while (true) {
                const std::uint32_t wakeSignal = this->wakeSignal.load(std::memory_order_acquire);
                if (stoken->stop_requested())
                    break;

                if constexpr (IdleBackoffMode == IdleBackoffMode::DISABLED) {
                    this->ProcessQueue(commandBuffer);
                    Update();
                    PAUSE;
                }
                else if constexpr (
                    IdleBackoffMode == IdleBackoffMode::YIELD ||
                    IdleBackoffMode == IdleBackoffMode::YIELD_LIMITED
                ) {
                    const std::uint32_t idleCount = this->ProcessQueue(commandBuffer);
                    if constexpr (IdleBackoffMode == IdleBackoffMode::YIELD) Update();

                    if (idleCount == 0)
                        continue;

                    if (idleCount <= spinIdleLimit) {
                        PAUSE;
                    }
                    else if (IdleBackoffMode == IdleBackoffMode::YIELD || idleCount <= yieldIdleLimit) {
                        std::this_thread::yield();
                    }
                    else {
                        this->wakeSignal.wait(wakeSignal, std::memory_order_acquire);
                    }
                }
                else if constexpr (IdleBackoffMode == IdleBackoffMode::TICK_RATE) {
                    this->ProcessQueue(commandBuffer);
                    Update();

                    nextTick = std::max(nextTick + tickPeriod, std::chrono::steady_clock::now());
                    std::this_thread::sleep_until(nextTick);
                }
                else if constexpr (IdleBackoffMode == IdleBackoffMode::WAKE_ON_REQUEST) {
                    this->ProcessQueue(commandBuffer);
                    this->wakeSignal.wait(wakeSignal, std::memory_order_acquire);
                }
            }
        }

        virtual void Update() {}
        virtual void Release() = 0;

    private:
        std::atomic<std::uint32_t> wakeSignal{0};
        std::uint32_t spinIdleLimit;
        std::uint32_t yieldIdleLimit;
        std::chrono::nanoseconds tickPeriod;

        void ReleaseStop() {
            Release();
            LOG(INFO, L"Thread is released");
            Logger::UnregisterThread();
            isRunning.store(false);
            isRunning.notify_all();
        }
    };
}
