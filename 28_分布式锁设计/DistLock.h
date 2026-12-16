#pragma once

#include <string>

class DistLock {
public:
    static DistLock* GetInst();

    std::string AcquireLock(const std::string& lockName,
                            int lockTimeout,
                            int acquireTimeout);

    bool ReleaseLock(const std::string& lockName,
                     const std::string& identifier);

private:
    DistLock() = default;
    std::string GenerateIdentifier();
};
