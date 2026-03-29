#include <iostream>
#include <queue>
#include <vector>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <chrono>
#include <atomic>
#include <map>
#include <string>

struct FileChunk {
    int chunk_id;
    int file_id;
    size_t size;
};

class FileDownload {
public:
    int file_id;
    std::vector<FileChunk> chunks;
    std::atomic<int> downloaded_chunks;

    // Конструктор по умолчанию
    FileDownload() : file_id(0), downloaded_chunks(0) {}

    FileDownload(int id, int num_chunks) : file_id(id), downloaded_chunks(0) {
        for (int i = 0; i < num_chunks; ++i) {
            FileChunk chunk;
            chunk.chunk_id = i;
            chunk.file_id = id;
            chunk.size = (size_t)(100 + (i * 10));
            chunks.push_back(chunk);
        }
    }

    // Конструктор копирования
    FileDownload(const FileDownload& other) : file_id(other.file_id), chunks(other.chunks),
        downloaded_chunks(other.downloaded_chunks.load()) {}

    // Оператор присваивания
    FileDownload& operator=(const FileDownload& other) {
        if (this != &other) {
            file_id = other.file_id;
            chunks = other.chunks;
            downloaded_chunks = other.downloaded_chunks.load();
        }
        return *this;
    }

    bool is_complete() const {
        return downloaded_chunks.load() == (int)chunks.size();
    }

    void mark_chunk_downloaded() {
        downloaded_chunks++;
    }
};

class DownloadManager {
    std::queue<FileChunk> queue;
    int active_count;
    int max_active;
    int chunk_count;
    int max_chunks;
    std::mutex active_mutex;
    std::mutex chunk_mutex;
    std::mutex queue_mutex;
    std::mutex files_mutex;
    std::condition_variable active_cv;
    std::condition_variable chunk_cv;
    std::atomic<int> completed_files;
    std::map<int, FileDownload> files;

public:
    DownloadManager() : active_count(0), max_active(2), chunk_count(0), max_chunks(3), completed_files(0) {}

    bool acquire_active(int timeout_ms) {
        std::unique_lock<std::mutex> lock(active_mutex);
        return active_cv.wait_for(lock, std::chrono::milliseconds(timeout_ms), [this]() {
            return active_count < max_active;
            });
    }

    void release_active() {
        std::lock_guard<std::mutex> lock(active_mutex);
        active_count--;
        active_cv.notify_one();
    }

    bool acquire_chunk(int timeout_ms) {
        std::unique_lock<std::mutex> lock(chunk_mutex);
        return chunk_cv.wait_for(lock, std::chrono::milliseconds(timeout_ms), [this]() {
            return chunk_count < max_chunks;
            });
    }

    void release_chunk() {
        std::lock_guard<std::mutex> lock(chunk_mutex);
        chunk_count--;
        chunk_cv.notify_one();
    }

    void add_file(const FileDownload& file) {
        {
            std::lock_guard<std::mutex> lock(files_mutex);
            files[file.file_id] = file;
        }
        for (const auto& chunk : file.chunks) {
            std::lock_guard<std::mutex> lock(queue_mutex);
            queue.push(chunk);
        }
    }

    void process_chunk(const FileChunk& chunk) {
        std::cout << "[Thread " << std::this_thread::get_id()
            << "] downloading file " << chunk.file_id
            << ", chunk " << chunk.chunk_id
            << ", size " << chunk.size << " bytes" << std::endl;

        std::this_thread::sleep_for(std::chrono::milliseconds((int)(chunk.size / 10)));
        std::this_thread::yield();

        {
            std::lock_guard<std::mutex> lock(files_mutex);
            auto it = files.find(chunk.file_id);
            if (it != files.end()) {
                it->second.mark_chunk_downloaded();
                if (it->second.is_complete()) {
                    completed_files++;
                    std::cout << "[Thread " << std::this_thread::get_id()
                        << "] file " << chunk.file_id << " download complete!" << std::endl;
                }
            }
        }

        release_chunk();
    }

    void download_worker() {
        while (true) {
            if (!acquire_active(100)) {
                break;
            }

            FileChunk chunk;
            bool got_chunk = false;
            {
                std::lock_guard<std::mutex> lock(queue_mutex);
                if (!queue.empty()) {
                    chunk = queue.front();
                    queue.pop();
                    got_chunk = true;
                }
            }

            if (!got_chunk) {
                release_active();
                break;
            }

            if (!acquire_chunk(200)) {
                std::lock_guard<std::mutex> lock(queue_mutex);
                queue.push(chunk);
                release_active();
                continue;
            }

            {
                std::lock_guard<std::mutex> lock(active_mutex);
                active_count++;
            }

            process_chunk(chunk);
            release_active();
            std::this_thread::yield();
        }
    }

    int get_completed_files() const { return completed_files.load(); }
};

void run_task6() {
    std::cout << "Task 6: File Download Manager" << std::endl;

    DownloadManager manager;
    std::vector<std::thread> workers;

    for (int i = 1; i <= 3; ++i) {
        FileDownload file(i, 4);
        manager.add_file(file);
    }

    for (int i = 0; i < 3; ++i) {
        workers.emplace_back([&manager]() {
            manager.download_worker();
            });
    }

    for (auto& w : workers) {
        w.detach();
    }

    std::this_thread::sleep_for(std::chrono::seconds(5));
    std::cout << "\nCompleted files: " << manager.get_completed_files() << "/3" << std::endl;
    std::cout << "Task 6 completed" << std::endl;
}