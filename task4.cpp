#include <iostream>
#include <queue>
#include <vector>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <chrono>
#include <random>
#include <string>

struct PrintJob {
    std::string doc;
    int priority;
    int id;
    bool operator<(const PrintJob& other) const {
        return priority < other.priority;
    }
};

class PrinterQueue {
    int n_printers;
    int available;
    std::mutex mtx;
    std::condition_variable cv;
    std::priority_queue<PrintJob> queue;
    int next_id;

public:
    PrinterQueue(int printers) : n_printers(printers), available(printers), next_id(0) {}

    void printJob(std::string doc, int priority, int timeout_ms) {
        int job_id;
        {
            std::lock_guard<std::mutex> lock(mtx);
            job_id = next_id++;
        }

        std::unique_lock<std::mutex> lock(mtx);
        bool acquired = cv.wait_for(lock, std::chrono::milliseconds(timeout_ms), [this]() {
            return available > 0;
            });

        if (!acquired) {
            queue.push({ doc, priority, job_id });
            std::cout << "[Thread " << std::this_thread::get_id()
                << "] job " << job_id << " (priority=" << priority
                << ") enqueued due to timeout" << std::endl;
            return;
        }

        available--;

        std::cout << "[Thread " << std::this_thread::get_id()
            << "] job " << job_id << " (priority=" << priority
            << ") printing: " << doc << std::endl;

        lock.unlock();

        std::this_thread::sleep_for(std::chrono::milliseconds(500 + (10 - priority) * 50));
        std::this_thread::yield();

        std::cout << "[Thread " << std::this_thread::get_id()
            << "] job " << job_id << " completed" << std::endl;

        {
            std::lock_guard<std::mutex> lock2(mtx);
            available++;
            if (!queue.empty()) {
                PrintJob next = queue.top();
                queue.pop();
                available--;
                std::cout << "[Thread " << std::this_thread::get_id()
                    << "] starting queued job " << next.id
                    << " (priority=" << next.priority << ")" << std::endl;
            }
        }
        cv.notify_one();
    }
};

void run_task4() {
    std::cout << "Task 4: Printer Queue with Priority" << std::endl;

    PrinterQueue printer_queue(2);
    std::vector<std::thread> threads;
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> priority_dist(1, 10);
    std::uniform_int_distribution<> delay_dist(100, 500);

    std::vector<std::string> docs = { "Report.pdf", "Invoice.doc", "Photo.jpg", "Contract.pdf", "Spreadsheet.xlsx" };

    for (int i = 0; i < 8; ++i) {
        int priority = priority_dist(gen);
        std::string doc = docs[i % docs.size()];
        threads.emplace_back([&printer_queue, doc, priority, &delay_dist, &gen]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(delay_dist(gen)));
            printer_queue.printJob(doc, priority, 300);
            std::this_thread::yield();
            });
    }

    for (auto& t : threads) {
        t.detach();
    }

    std::this_thread::sleep_for(std::chrono::seconds(5));
    std::cout << "Task 4 completed" << std::endl;
}