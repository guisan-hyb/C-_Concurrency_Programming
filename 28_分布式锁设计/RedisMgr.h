#pragma once

#include <chrono>
#include <memory>
#include <string>

#include <sw/redis++/redis++.h>

class RedisMgr {
public:
    static RedisMgr* GetInst();
    ~RedisMgr();

    bool Ping();
    bool Get(const std::string& key, std::string& val);
    bool Set(const std::string& key, const std::string& val);
    bool Del(const std::string& key);
    bool ExistsKey(const std::string& key);
    bool SetNxWithExpire(const std::string& key,
                         const std::string& val,
                         std::chrono::seconds ttl);
    bool CompareAndDel(const std::string& key, const std::string& val);

    void Close() {
        _redis.reset();
    }

private:
    RedisMgr();
    bool CheckRedis();

    std::unique_ptr<sw::redis::Redis> _redis;
};
