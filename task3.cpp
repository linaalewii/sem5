#include <iostream>
#include <vector>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <chrono>
#include <random>

template<typename T>
class SemaphoreBuffer {
    std::vector<std::vector<T>> buffers;
    std::vector<int> empty_count;
    std::vector<int> full_count;
    std::vector<std::mutex> mtx;
    std::vector<std::condition_variable> empty_cv;
    std::vector<std::condition_variable> full_cv;
    int buffer_size;

public:
    SemaphoreBuffer(int num_buffers, int buf_size)
        : buffers(num_buffers), empty_count(num_buffers, buf_size),
        full_count(num_buffers, 0), mtx(num_buffers),
        empty_cv(num_buffers), full_cv(num_buffers), buffer_size(buf_size) {}

    void produce(T value, int buffer_index, int timeout_ms) {
        std::unique_lock<std::mutex> lock(mtx[buffer_index]);
        bool acquired = empty_cv[buffer_index].wait_for(lock, std::chrono::milliseconds(timeout_ms),
            [this, buffer_index]() { return empty_count[buffer_index] > 0; });

        if (!acquired) {
            std::cout << "[Thread " << std::this_thread::get_id()
                << "] buffer " << buffer_index << " produce timeout" << std::endl;
            return;
        }

        empty_count[buffer_index]--;
        buffers[buffer_index].push_back(value);
        full_count[buffer_index]++;

        std::cout << "[Thread " << std::this_thread::get_id()
            << "] produced " << value << " to buffer " << buffer_index << std::endl;

        full_cv[buffer_index].notify_one();
        std::this_thread::yield();
    }

    T consume(int buffer_index, int timeout_ms) {
        std::unique_lock<std::mutex> lock(mtx[buffer_index]);
        bool acquired = full_cv[buffer_index].wait_for(lock, std::chrono::milliseconds(timeout_ms),
            [this, buffer_index]() { return full_count[buffer_index] > 0; });

        if (!acquired) {
            std::cout << "[Thread " << std::this_thread::get_id()
                << "] buffer " << buffer_index << " consume timeout" << std::endl;
            return T();
        }

        full_count[buffer_index]--;
        T value = buffers[buffer_index].back();
        buffers[buffer_index].pop_back();
        empty_count[buffer_index]++;

        std::cout << "[Thread " << std::this_thread::get_id()
            << "] consumed " << value << " from buffer " << buffer_index << std::endl;

        empty_cv[buffer_index].notify_one();
        std::this_thread::yield();
        return value;
    }
};

void run_task3() {
    std::cout << "Task 3: Producer-Consumer with Multiple Buffers" << std::endl;

    SemaphoreBuffer<int> buffer(3, 2);
    std::vector<std::thread> threads;
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> buf_dist(0, 2);
    std::uniform_int_distribution<> delay_dist(50, 200);

    for (int i = 0; i < 4; ++i) {
        threads.emplace_back([&buffer, &buf_dist, &delay_dist, &gen, i]() {
            for (int j = 0; j < 3; ++j) {
                int idx = buf_dist(gen);
                buffer.produce(i * 10 + j, idx, 200);
                std::this_thread::sleep_for(std::chrono::milliseconds(delay_dist(gen)));
            }
            });
    }

    for (int i = 0; i < 4; ++i) {
        threads.emplace_back([&buffer, &buf_dist, &delay_dist, &gen]() {
            for (int j = 0; j < 3; ++j) {
                int idx = buf_dist(gen);
                buffer.consume(idx, 200);
                std::this_thread::sleep_for(std::chrono::milliseconds(delay_dist(gen)));
            }
            });
    }

    for (auto& t : threads) {
        t.detach();
    }

    std::this_thread::sleep_for(std::chrono::seconds(3));
    std::cout << "Task 3 completed" << std::endl;
}