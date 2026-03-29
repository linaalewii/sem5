#include <iostream>
#include <vector>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <chrono>
#include <random>
#include <atomic>

template<typename T>
class ResourcePool {
    std::vector<T> resources;
    std::mutex mtx;
    std::condition_variable cv;
    int available;
    int max_resources;
    std::atomic<int> failed_attempts;

public:
    ResourcePool(const std::vector<T>& res, int max_res)
        : resources(res), available(max_res), max_resources(max_res), failed_attempts(0) {}

    T acquire(int priority, int timeout_ms) {
        std::unique_lock<std::mutex> lock(mtx);
        bool acquired = cv.wait_for(lock, std::chrono::milliseconds(timeout_ms), [this]() {
            return available > 0;
            });

        if (!acquired) {
            failed_attempts++;
            throw std::runtime_error("Resource acquisition timeout");
        }

        available--;
        T resource = resources.back();
        resources.pop_back();

        std::cout << "[Thread " << std::this_thread::get_id()
            << "] priority=" << priority << " acquired resource" << std::endl;
        return resource;
    }

    void release(T resource, int priority) {
        {
            std::lock_guard<std::mutex> lock(mtx);
            resources.push_back(resource);
            available++;
        }
        cv.notify_one();
        std::cout << "[Thread " << std::this_thread::get_id()
            << "] priority=" << priority << " released resource" << std::endl;
    }

    int get_failed_attempts() const { return failed_attempts.load(); }
};

void run_task1() {
    std::cout << "Task 1: Resource Pool with Priorities" << std::endl;

    std::vector<int> resources = { 1, 2, 3 };
    ResourcePool<int> pool(resources, 2);
    std::vector<std::thread> threads;
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> priority_dist(1, 10);
    std::uniform_int_distribution<> delay_dist(100, 500);

    for (int i = 0; i < 5; ++i) {
        int priority = priority_dist(gen);
        threads.emplace_back([&pool, priority, &delay_dist, &gen]() {
            try {
                int res = pool.acquire(priority, 300);
                std::this_thread::sleep_for(std::chrono::milliseconds(delay_dist(gen)));
                pool.release(res, priority);
            }
            catch (const std::exception& e) {
                std::cout << "[Thread " << std::this_thread::get_id()
                    << "] priority=" << priority << " failed: " << e.what() << std::endl;
            }
            std::this_thread::yield();
            });
    }

    for (auto& t : threads) {
        t.detach();
    }

    std::this_thread::sleep_for(std::chrono::seconds(3));
    std::cout << "\nFailed attempts: " << pool.get_failed_attempts() << std::endl;
    std::cout << "Task 1 completed" << std::endl;
}