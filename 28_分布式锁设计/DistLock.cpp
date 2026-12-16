#include "DistLock.h"
#include "RedisMgr.h"

#include <atomic>
#include <chrono>
#include <random>
#include <sstream>
#include <string>
#include <thread>

DistLock* DistLock::GetInst() {
    static DistLock instance;
    return &instance;
}

std::string DistLock::GenerateIdentifier() {
    static std::atomic<unsigned long long> sequence(0);

    unsigned long long now = static_cast<unsigned long long>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    std::random_device random_device;
    unsigned long long random_value = random_device();
    unsigned long long seq = sequence.fetch_add(1);

    std::ostringstream oss;
    oss << std::hex << now << random_value << seq;
    return oss.str();
}

std::string DistLock::AcquireLock(const std::string& lockName,
                                  int lockTimeout,
                                  int acquireTimeout) {
    if (lockTimeout <= 0 || acquireTimeout < 0) {
        return "";
    }

    std::string identifier = GenerateIdentifier();
    std::string lockKey = "lock:" + lockName;
    std::chrono::steady_clock::time_point deadline =
        std::chrono::steady_clock::now() +
        std::chrono::seconds(acquireTimeout);

    while (true) {
        if (RedisMgr::GetInst()->SetNxWithExpire(
                lockKey, identifier, std::chrono::seconds(lockTimeout))) {
            return identifier;
        }

        if (std::chrono::steady_clock::now() >= deadline) {
            return "";
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

bool DistLock::ReleaseLock(const std::string& lockName,
                           const std::string& identifier) {
    std::string lockKey = "lock:" + lockName;
    return RedisMgr::GetInst()->CompareAndDel(lockKey, identifier);
}
