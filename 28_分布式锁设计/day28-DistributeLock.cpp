#include "DistLock.h"
#include "RedisMgr.h"

#include <chrono>
#include <exception>
#include <iostream>
#include <string>
#include <thread>

void TestRedis() {
    if (!RedisMgr::GetInst()->Ping()) {
        std::cout << "Connect to redisServer failed" << std::endl;
        return;
    }
    std::cout << "Connect to redisServer success" << std::endl;

    RedisMgr::GetInst()->Set("stest1", "value1");
    std::string value;
    if (RedisMgr::GetInst()->Get("stest1", value)) {
        std::cout << "The value of stest1 is " << value
                  << ", length is " << value.size() << std::endl;
    }

    std::cout << "stest1 exists: " << RedisMgr::GetInst()->ExistsKey("stest1")
              << std::endl;
    std::cout << "stest2 exists: " << RedisMgr::GetInst()->ExistsKey("stest2")
              << std::endl;
}

void TestDisLock() {
    std::string lockId =
        DistLock::GetInst()->AcquireLock("my_resource", 10, 5);

    if (lockId.empty()) {
        std::cout << "Failed to acquire the lock" << std::endl;
        return;
    }

    std::cout << "Acquired the lock, identifier: " << lockId << std::endl;

    std::this_thread::sleep_for(std::chrono::seconds(2));

    if (DistLock::GetInst()->ReleaseLock("my_resource", lockId)) {
        std::cout << "Released the lock successfully" << std::endl;
    } else {
        std::cout << "Failed to release the lock" << std::endl;
    }
}

int main() {
    try {
        // 与参考 demo 一致，默认只运行分布式锁演示；
        // 如果想同时查看普通 Redis 命令，可在这里调用 TestRedis()。
        TestDisLock();
    }
    catch (const std::exception& e) {
        std::cerr << "Exception: " << e.what() << std::endl;
        RedisMgr::GetInst()->Close();
        return 1;
    }

    RedisMgr::GetInst()->Close();
    return 0;
}
