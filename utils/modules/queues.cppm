module;

#include <moodycamel/concurrentqueue.h>
#include <readerwriterqueue.h>

export module utils:queues;
import std;

export namespace moodycamel {
    using moodycamel::ReaderWriterQueue;
    using moodycamel::ConcurrentQueue;
}

export namespace ee_utils {

    template <typename TElement>
    class LockedQueue {
    public:
        bool try_enqueue(const TElement& element) {
            const std::scoped_lock lock(mutex);
            elements.push_back(element);
            return true;
        }

        bool try_enqueue(TElement&& element) {
            const std::scoped_lock lock(mutex);
            elements.push_back(std::move(element));
            return true;
        }

        bool try_dequeue(TElement& destination) {
            const std::scoped_lock lock(mutex);
            if (elements.empty())
                return false;

            destination = std::move(elements.front());
            elements.pop_front();
            return true;
        }

    private:
        std::mutex mutex;
        std::deque<TElement> elements;
    };

    template <typename TQueue, typename TElement> concept IThreadSafeQueue =
        std::constructible_from<TQueue, std::size_t> &&
        requires(TQueue queue, TElement element, TElement& destination) {
            { queue.try_enqueue(std::move(element)) } -> std::same_as<bool>;
            { queue.try_dequeue(destination) } -> std::same_as<bool>;
        };
}
