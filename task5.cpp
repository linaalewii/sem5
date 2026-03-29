#include <iostream>
#include <queue>
#include <vector>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <chrono>
#include <random>
#include <atomic>

struct Task {
    int id;
    int required_slots;
    int duration_ms;
    int priority;
    bool operator<(const Task& other) const {
        return priority < other.priority;
    }
};

class TaskScheduler {
    std::priority_queue<Task> queue;
    int available_slots;
    int total_slots;
    std::mutex queue_mutex;
    std::mutex resource_mutex;
    std::condition_variable resource_cv;
    std::atomic<int> completed_tasks;
    std::atomic<long long> total_wait_time;
    std::atomic<int> tasks_processed;

public:
    TaskScheduler(int total_slots) : available_slots(total_slots), total_slots(total_slots),
        completed_tasks(0), total_wait_time(0), tasks_processed(0) {}

    void submit(Task task) {
        std::lock_guard<std::mutex> lock(queue_mutex);
        queue.push(task);
    }

    bool acquire_slots(int slots, int timeout_ms) {
        std::unique_lock<std::mutex> lock(resource_mutex);
        return resource_cv.wait_for(lock, std::chrono::milliseconds(timeout_ms), [this, slots]() {
            return available_slots >= slots;
            });
    }

    void release_slots(int slots) {
        std::lock_guard<std::mutex> lock(resource_mutex);
        available_slots += slots;
        resource_cv.notify_one();
    }

    void worker() {
        while (true) {
            Task task;
            {
                std::lock_guard<std::mutex> lock(queue_mutex);
                if (queue.empty()) break;
                task = queue.top();
                queue.pop();
            }

            auto start_wait = std::chrono::steady_clock::now();

            if (!acquire_slots(task.required_slots, 1000)) {
                std::lock_guard<std::mutex> lock(queue_mutex);
                queue.push(task);
                continue;
            }

            auto wait_time = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - start_wait).count();
            total_wait_time += (long long)wait_time;
            tasks_processed++;

            std::cout << "[Thread " << std::this_thread::get_id()
                << "] executing task " << task.id
                << " (priority=" << task.priority
                << ", slots=" << task.required_slots
                << ", wait=" << wait_time << "ms)" << std::endl;

            std::this_thread::sleep_for(std::chrono::milliseconds(task.duration_ms));
            std::this_thread::yield();

            release_slots(task.required_slots);
            completed_tasks++;

            std::cout << "[Thread " << std::this_thread::get_id()
                << "] completed task " << task.id << std::endl;
        }
    }

    int get_completed() const { return completed_tasks.load(); }
    double avg_wait_time() const {
        if (tasks_processed == 0) return 0;
        return (double)total_wait_time.load() / tasks_processed.load();
    }
};

void run_task5() {
    std::cout << "Task 5: Task Scheduler with Resource Limits" << std::endl;

    TaskScheduler scheduler(3);
    std::vector<std::thread> workers;
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> slot_dist(1, 2);
    std::uniform_int_distribution<> duration_dist(200, 600);
    std::uniform_int_distribution<> priority_dist(1, 10);

    for (int i = 1; i <= 10; ++i) {
        scheduler.submit({ i, slot_dist(gen), duration_dist(gen), priority_dist(gen) });
    }

    for (int i = 0; i < 3; ++i) {
        workers.emplace_back([&scheduler]() {
            scheduler.worker();
            std::this_thread::yield();
            });
    }

    for (auto& w : workers) {
        w.detach();
    }

    std::this_thread::sleep_for(std::chrono::seconds(5));
    std::cout << "\nCompleted tasks: " << scheduler.get_completed()
        << "\nAverage wait time: " << scheduler.avg_wait_time() << "ms" << std::endl;
    std::cout << "Task 5 completed" << std::endl;
}