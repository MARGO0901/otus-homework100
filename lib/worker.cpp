#include "worker.h"

#include <ctime>
#include <iomanip>
#include <iostream>
#include <fstream>
#include <chrono>
#include <mutex>
#include <ostream>
#include <string>
#include <thread>
#include <utility>
#include <iomanip>

namespace async {

// Определение статических членов
std::queue<GlobalWorker::Message> GlobalWorker::consoleQueue;
std::queue<GlobalWorker::Message> GlobalWorker::fileQueue;

std::mutex GlobalWorker::consoleMutex;
std::mutex GlobalWorker::fileMutex;

std::atomic<bool> GlobalWorker::running{false};
std::future<void> GlobalWorker::consoleFuture;
std::future<void> GlobalWorker::file1Future;
std::future<void> GlobalWorker::file2Future;

void GlobalWorker::start() {
    if (!running) {
        running = true;

        consoleFuture = std::async(std::launch::async, []() {
            while(running) {
                std::this_thread::sleep_for(std::chrono::milliseconds(10));

                std::lock_guard<std::mutex> lock(consoleMutex);       
                while (!consoleQueue.empty()) {
                    auto msg = std::move(consoleQueue.front());
                    consoleQueue.pop();
                    std::cout << msg.data << std::endl;
                }
            }
        });

        file1Future = std::async(std::launch::async, [](){
            //std::cout << "worker1" << std::endl;
            fileWorker(1);
        });

        file2Future = std::async(std::launch::async, []() {
            //std::cout << "worker2" << std::endl;
            fileWorker(2);});
    }
}

void GlobalWorker::fileWorker(int workerId) {

    // Счетчик должен быть статическим для всех worker'ов
    static std::atomic<int> msg_counter{0};

    while(running) {
        Message msg;
        bool has_message = false;

        {
            std::lock_guard<std::mutex> lock(GlobalWorker::fileMutex);
            if (!fileQueue.empty()) {
                msg = std::move(fileQueue.front());
                fileQueue.pop();
                has_message = true;
            }
        }
                               
        if (has_message) {

            auto now = std::chrono::system_clock::now();
            std::time_t t = std::chrono::system_clock::to_time_t(now);
            std::tm tm = *std::localtime(&t);

            auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()) % 1000;

            std::stringstream ss;
            ss << std::put_time(&tm, "%Y-%m-%d_%H:%M:%S");
            ss << "." << std::setfill('0') << std::setw(3) << ms.count();

            int counter = ++msg_counter;
            ss << "_" << std::setfill('0') << std::setw(4) << counter;
            
            std::string filename = ss.str() + "_worker" + std::to_string(workerId) + ".log";

            std::ofstream file(filename, std::ios::app);

            if (!file.is_open()) {
                std::cerr << "Failed to open file: " << filename << std::endl;
                continue;
            }

            file << msg.data << std::endl;
            
            file.flush();
            file.close();
            
        } else {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));     
        }        
    }
}

void GlobalWorker::stop() {
    running = false;
    if (consoleFuture.valid()) consoleFuture.wait();
    if (file1Future.valid()) file1Future.wait();
    if (file2Future.valid()) file2Future.wait();
}

void GlobalWorker::logToConsole(int handlerId, const std::string& data) {
    std::lock_guard<std::mutex> lock(consoleMutex);
    consoleQueue.push({handlerId, data});
}

void GlobalWorker::logToFile(int handlerId, const std::string& data) {
    std::lock_guard<std::mutex> lock(fileMutex);
    fileQueue.push({handlerId, data});
}


}