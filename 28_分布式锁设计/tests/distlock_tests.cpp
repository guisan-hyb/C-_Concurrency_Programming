#include "DistLock.h"
#include "RedisMgr.h"

#include <atomic>
#include <chrono>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

static int g_failed = 0;

static bool Check(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "  check failed: " << message << std::endl;
        return false;
    }
    return true;
}

static std::string MakeLockName(const std::string& name) {
    static std::atomic<unsigned long long> counter(0);
    unsigned long long now = static_cast<unsigned long long>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    unsigned long long seq = counter.fetch_add(1);

    return "distlock:test:" + std::to_string(now) + ":" +
           std::to_string(seq) + ":" + name;
}

static bool TestBasic() {
    std::string lockName = MakeLockName("basic");
    std::string lockKey = "lock:" + lockName;

    std::string identifier =
        DistLock::GetInst()->AcquireLock(lockName, 5, 1);
    if (!Check(!identifier.empty(), "acquire failed")) {
        return false;
    }

    std::string value;
    if (!Check(RedisMgr::GetInst()->Get(lockKey, value),
               "could not read lock value") ||
        !Check(value == identifier,
               "lock value does not equal identifier")) {
        return false;
    }

    if (!Check(DistLock::GetInst()->ReleaseLock(lockName, identifier),
               "owner could not release the lock")) {
        return false;
    }
    if (!Check(!DistLock::GetInst()->ReleaseLock(lockName, identifier),
               "lock was released twice")) {
        return false;
    }

    return true;
}

static bool TestOwnership() {
    std::string lockName = MakeLockName("ownership");
    std::string lockKey = "lock:" + lockName;

    std::string owner =
        DistLock::GetInst()->AcquireLock(lockName, 5, 1);
    if (!Check(!owner.empty(), "owner could not acquire the lock")) {
        return false;
    }

    std::chrono::steady_clock::time_point start =
        std::chrono::steady_clock::now();
    std::string contender =
        DistLock::GetInst()->AcquireLock(lockName, 5, 1);
    std::chrono::milliseconds elapsed =
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start);

    if (!Check(contender.empty(), "contender acquired a held lock") ||
        !Check(elapsed >= std::chrono::milliseconds(800),
               "contender did not wait for the acquire timeout") ||
        !Check(elapsed < std::chrono::seconds(4),
               "contender waited far beyond the acquire timeout")) {
        return false;
    }

    if (!Check(!DistLock::GetInst()->ReleaseLock(lockName, "not-the-owner"),
               "non-owner released the lock")) {
        return false;
    }

    std::string value;
    if (!Check(RedisMgr::GetInst()->Get(lockKey, value),
               "could not read lock after wrong release") ||
        !Check(value == owner, "wrong release changed the lock owner")) {
        return false;
    }

    return Check(DistLock::GetInst()->ReleaseLock(lockName, owner),
                 "owner could not release the lock");
}

static bool TestExpiredOwner() {
    std::string lockName = MakeLockName("expiry");
    std::string lockKey = "lock:" + lockName;

    std::string oldOwner =
        DistLock::GetInst()->AcquireLock(lockName, 1, 1);
    if (!Check(!oldOwner.empty(), "old owner could not acquire the lock")) {
        return false;
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(1300));

    std::string newOwner =
        DistLock::GetInst()->AcquireLock(lockName, 5, 2);
    if (!Check(!newOwner.empty(), "new owner could not acquire after expiry") ||
        !Check(oldOwner != newOwner, "new owner reused the old identifier")) {
        return false;
    }

    if (!Check(!DistLock::GetInst()->ReleaseLock(lockName, oldOwner),
               "expired owner released the new owner's lock")) {
        return false;
    }

    std::string value;
    if (!Check(RedisMgr::GetInst()->Get(lockKey, value),
               "could not read new lock value") ||
        !Check(value == newOwner, "old owner changed the new lock value")) {
        return false;
    }

    return Check(DistLock::GetInst()->ReleaseLock(lockName, newOwner),
                 "new owner could not release the lock");
}

struct ThreadTestData {
    std::string lockName;
    std::atomic<int> active;
    std::atomic<int> acquired;
    std::atomic<int> released;
    std::atomic<bool> overlap;

    ThreadTestData() : active(0), acquired(0), released(0), overlap(false) {
    }
};

static void ThreadWorker(ThreadTestData* data) {
    for (int i = 0; i < 5; ++i) {
        std::string identifier =
            DistLock::GetInst()->AcquireLock(data->lockName, 5, 10);
        if (identifier.empty()) {
            return;
        }

        data->acquired.fetch_add(1);
        int current = data->active.fetch_add(1) + 1;
        if (current != 1) {
            data->overlap.store(true);
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(25));
        data->active.fetch_sub(1);

        if (!DistLock::GetInst()->ReleaseLock(data->lockName, identifier)) {
            return;
        }
        data->released.fetch_add(1);
    }
}

static bool TestThreads() {
    ThreadTestData data;
    data.lockName = MakeLockName("threads");

    std::vector<std::thread> workers;
    for (int i = 0; i < 4; ++i) {
        workers.push_back(std::thread(ThreadWorker, &data));
    }
    for (std::size_t i = 0; i < workers.size(); ++i) {
        workers[i].join();
    }

    return Check(data.acquired.load() == 20,
                 "not every thread acquired the lock 5 times") &&
           Check(data.released.load() == 20,
                 "not every acquired lock was released") &&
           Check(!data.overlap.load(),
                 "more than one thread entered the critical section");
}

int main() {
    if (!RedisMgr::GetInst()->Ping()) {
        std::cerr << "[SKIP] Redis is not reachable. Check DISTLOCK_REDIS_* variables."
                  << std::endl;
        return 77;
    }

    std::cout << "[RUN] basic acquire and release" << std::endl;
    if (!TestBasic()) {
        ++g_failed;
    }

    std::cout << "[RUN] contention and ownership" << std::endl;
    if (!TestOwnership()) {
        ++g_failed;
    }

    std::cout << "[RUN] expired owner cannot delete a new lock" << std::endl;
    if (!TestExpiredOwner()) {
        ++g_failed;
    }

    std::cout << "[RUN] threads are mutually exclusive" << std::endl;
    if (!TestThreads()) {
        ++g_failed;
    }

    RedisMgr::GetInst()->Close();

    if (g_failed != 0) {
        std::cerr << g_failed << " test(s) failed" << std::endl;
        return 1;
    }

    std::cout << "All distributed-lock tests passed" << std::endl;
    return 0;
}
