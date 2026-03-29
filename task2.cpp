#include <iostream>
#include <vector>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <chrono>
#include <random>
#include <atomic>

class ParkingLot {
    int capacity;
    int available;
    std::mutex mtx;
    std::condition_variable cv;
    std::atomic<int> occupied;

public:
    ParkingLot(int cap) : capacity(cap), available(cap), occupied(0) {}

    void park(bool isVIP, int timeout_ms) {
        std::unique_lock<std::mutex> lock(mtx);
        bool acquired = cv.wait_for(lock, std::chrono::milliseconds(timeout_ms), [this]() {
            return available > 0;
            });

        if (!acquired) {
            std::cout << "[Thread " << std::this_thread::get_id()
                << "] " << (isVIP ? "VIP" : "Regular")
                << " parking timeout after " << timeout_ms << "ms" << std::endl;
            return;
        }

        available--;
        occupied++;
        std::cout << "[Thread " << std::this_thread::get_id()
            << "] " << (isVIP ? "VIP" : "Regular")
            << " parked. Occupied: " << occupied.load()
            << ", Free: " << available << std::endl;

        lock.unlock();

        std::this_thread::sleep_for(std::chrono::milliseconds(500 + (isVIP ? 0 : 200)));
        std::this_thread::yield();

        {
            std::lock_guard<std::mutex> lock2(mtx);
            available++;
            occupied--;
            std::cout << "[Thread " << std::this_thread::get_id()
                << "] " << (isVIP ? "VIP" : "Regular")
                << " left. Occupied: " << occupied.load()
                << ", Free: " << available << std::endl;
        }
        cv.notify_one();
    }

    void set_capacity(int new_cap) {
        std::lock_guard<std::mutex> lock(mtx);
        capacity = new_cap;
        available = new_cap - occupied.load();
    }
};

void run_task2() {
    std::cout << "Task 2: Parking Lot with VIP" << std::endl;

    ParkingLot lot(3);
    std::vector<std::thread> threads;
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> type_dist(0, 3);
    std::uniform_int_distribution<> delay_dist(100, 400);

    for (int i = 0; i < 10; ++i) {
        bool isVIP = (type_dist(gen) == 0);
        threads.emplace_back([&lot, isVIP, &delay_dist, &gen]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(delay_dist(gen)));
            lot.park(isVIP, 300);
            std::this_thread::yield();
            });
    }

    for (auto& t : threads) {
        t.detach();
    }

    std::this_thread::sleep_for(std::chrono::seconds(4));
    std::cout << "Task 2 completed" << std::endl;
}