# day28 分布式锁：redis++ 版

这个练习按照 `boostasio-learn/network/day27-DistributeLock` 中
`day28-DistributeLock` 的结构重写，把原来的 hiredis C API 换成同步版
`redis-plus-plus`，并加入 CMake、vcpkg manifest 和 C++ 自动测试。

代码按 `RedisMgr` 包装 redis++ 的风格组织，主要保留分布式锁需要的内容：

- `RedisMgr` 负责连接池和 Redis 命令。
- `DistLock` 负责生成令牌、重试获取和释放锁。
- `day28-DistributeLock.cpp` 保留普通 Redis 和分布式锁演示。
- 不包含跨进程管理、Win32/POSIX API 或其他与学习锁无关的系统编程。

## 学习文档

- [代码实现详细解析](docs/01-代码实现详细解析.md)：解释 `RedisMgr`、`DistLock`、
  redis++ 接口、连接池、锁流程和测试代码。
- [Redis 与 Lua 零基础教程](docs/02-Redis-Lua脚本详解.md)：先讲 Lua 变量、判断、
  函数和表，再讲 Redis 执行 Lua 的方式、原子性以及最终的锁释放脚本。

## 目录

```text
.
├─ CMakeLists.txt
├─ CMakePresets.json
├─ vcpkg.json
├─ RedisConfig.h / RedisConfig.cpp
├─ RedisMgr.h / RedisMgr.cpp
├─ DistLock.h / DistLock.cpp
├─ day28-DistributeLock.cpp
├─ tests/
│  └─ distlock_tests.cpp
└─ docs/
   ├─ 01-代码实现详细解析.md
   └─ 02-Redis-Lua脚本详解.md
```

## 构建

要求 Windows、Visual Studio 2022、CMake 3.23+、vcpkg。`CMakeLists.txt` 本身的最低
版本是 3.20，项目提供的预设需要 3.23+。当前预设假设 vcpkg 位于 `C:/vcpkg`，
依赖架构为 `x64-windows`。

```powershell
cmake --preset windows-x64
cmake --build --preset debug
```

vcpkg 根据 `vcpkg.json` 准备 `redis-plus-plus` 和它依赖的 `hiredis`。

## Redis 配置

默认连接 `127.0.0.1:6379`，无密码，数据库 0。也可以连接虚拟机中的 Redis：

```powershell
$env:DISTLOCK_REDIS_HOST = "192.168.182.129"
$env:DISTLOCK_REDIS_PORT = "6379"
$env:DISTLOCK_REDIS_DB = "0"
# 按需设置：
# $env:DISTLOCK_REDIS_USER = "default"
# $env:DISTLOCK_REDIS_PASSWORD = "..."
```

不要把真实密码写进源码或提交到仓库。

## 运行 demo

```powershell
.\build\windows-x64\Debug\day28-DistributeLock.exe
```

默认运行 `TestDisLock()`：获取 `lock:my_resource`，持有约 2 秒后释放。
`TestRedis()` 保留在源码中，需要时可以手动从 `main()` 调用。

## 运行测试

```powershell
ctest --preset debug
```

测试使用独立 key 前缀，不执行 `FLUSHDB`。Redis 不可达时测试返回 77，CTest
显示为 skipped。覆盖内容：

1. 基本获取、读取令牌、正确释放和重复释放失败。
2. 争锁等待超时，以及错误令牌不能释放原持有者的锁。
3. 锁过期后新持有者成功获取，旧令牌不能删除新锁。
4. 4 个线程反复争锁，检查临界区内是否同时出现多个线程。

## 独立实现检查点

- 获取锁使用一条原子的 `SET key token NX PX ttl`。
- 每次获取都生成新的令牌。
- 释放时用 Lua 原子地比较令牌后再删除。
- 等待时限由本地 `steady_clock` 控制，不要在 C++ 中先 GET 再 DEL。
- 当前 demo 没有续期和 fencing token，只用于学习单节点 Redis 锁的基本原理。
