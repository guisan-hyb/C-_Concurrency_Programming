# Redis 与 Lua 零基础教程

这份文档不要求你学过 Lua。前半部分从变量、判断、函数和表开始，后半部分才讲 Redis 怎样执行 Lua，最后才把它用到分布式锁的释放操作上。

## 1. Lua 是什么

Lua 是一门很小的编程语言，文件通常以 `.lua` 结尾。它常被嵌入其他程序，让程序可以执行用户提供的小段脚本。

Redis 内置了 Lua 解释器。客户端把一段 Lua 文本发给 Redis，Redis 执行以后把结果返回给客户端。

最简单的例子：

```lua
return 1
```

这段脚本没有变量、没有循环，只返回数字 1。

## 2. 第一次在 Redis 中执行 Lua

在带有 `redis-cli` 的机器上输入：

```text
redis-cli
```

进入 Redis 命令行后执行：

```text
EVAL "return 1" 0
```

会看到：

```text
(integer) 1
```

可以拆开看：

```text
EVAL       让 Redis 执行 Lua 脚本
"return 1" 脚本内容
0          脚本后面有多少个 key
```

再执行：

```text
EVAL "return 'hello'" 0
```

返回：

```text
"hello"
```

`0` 的含义和脚本里的变量无关。它属于 `EVAL` 命令格式，后面讲 `KEYS` 时会解释。

## 3. 注释

Lua 用两个减号写单行注释：

```lua
-- 这是注释，Redis 不会执行
return 10
```

也可以写多行注释：

```lua
--[[
这是多行注释
可以写很多说明
]]
return 10
```

注释只帮助人阅读，不会影响执行结果。

## 4. 变量

Lua 中给变量赋值很简单：

```lua
local name = "Tom"
local age = 18
return age
```

`local` 表示局部变量，只在当前脚本或当前函数范围内有效。平时写短脚本时，建议默认用 `local`，避免变量互相影响。

变量名可以包含字母、数字和下划线，但不能以数字开头。例如：

```lua
local user_name = "Tom"
local count1 = 10
```

变量不像 C++ 那样必须在前面写类型。直接赋值，Lua 自己知道右侧是什么值。

## 5. 基本值类型

### 5.1 数字

```lua
local a = 10
local b = 3.14
return a + 5
```

可以是整数或小数。常用运算：

```lua
a + b
a - b
a * b
a / b
a % b
```

`%` 是取余数。

### 5.2 字符串

单引号和双引号都可以：

```lua
local first = "hello"
local second = 'world'
return first
```

字符串拼接用两个点：

```lua
local name = "Tom"
return "hello " .. name
```

结果是 `hello Tom`。

数字和字符串可以转换：

```lua
local number = tonumber("123")
return number + 1
```

`tonumber` 把字符串转成数字。Redis 通过 `ARGV` 传进来的参数通常是字符串，需要计算时要先转换。

反过来用：

```lua
return tostring(123)
```

得到字符串 `"123"`。

### 5.3 布尔值

Lua 的布尔值只有：

```lua
true
false
```

例如：

```lua
local ready = true
if ready then
    return "yes"
end
return "no"
```

### 5.4 nil

`nil` 表示“没有值”。

```lua
local value = nil
```

变量还没赋值时也是 `nil`。如果表里没有某个字段，取出来也是 `nil`。

要注意：在普通 Lua 中，`nil` 和 `false` 不相等：

```lua
nil == false  -- 结果是 false
```

但 Redis 将“不存在的 Redis 字符串”传给 Lua 时，会使用 `false`。这一点在 Redis 部分再详细说明。

### 5.5 查看类型

Lua 提供 `type`：

```lua
return type(123)
```

返回 `"number"`。

常见结果有：

```text
nil
boolean
number
string
table
function
```

## 6. 条件判断

Lua 的 `if` 长这样：

```lua
local count = 5

if count > 3 then
    return "big"
else
    return "small"
end
```

基本格式：

```lua
if 条件 then
    -- 条件成立
else
    -- 条件不成立
end
```

多个条件：

```lua
local score = 75

if score >= 90 then
    return "A"
elseif score >= 60 then
    return "pass"
else
    return "fail"
end
```

注意 Lua 用 `then`，最后必须有 `end`。

### 6.1 比较运算符

```lua
a == b    相等
a ~= b    不相等
a > b     大于
a < b     小于
a >= b    大于等于
a <= b    小于等于
```

Lua 的不等号是 `~=`，不是 `!=`。

### 6.2 逻辑运算

```lua
and    并且
or     或者
not    不是
```

例子：

```lua
local age = 20
local has_ticket = true

if age >= 18 and has_ticket then
    return "allow"
end
return "deny"
```

### 6.3 哪些值是“假”

Lua 中只有两个值是假：

```lua
nil
false
```

其他值在条件判断里都当作真，包括：

```lua
0
""
```

这和某些语言不同。在 Lua 中，数字 0 和空字符串都不是假。

## 7. 循环

最简单的数字循环：

```lua
local sum = 0

for i = 1, 5 do
    sum = sum + i
end

return sum
```

`for i = 1, 5 do` 表示 `i` 依次取 1、2、3、4、5。最后返回 15。

Lua 的数字循环是包含两端的，1 和 5 都会取到。

`while` 循环：

```lua
local i = 1
local sum = 0

while i <= 5 do
    sum = sum + i
    i = i + 1
end

return sum
```

分布式锁脚本通常很短，一般不需要循环。但读别人的 Lua 时会经常看到 `for` 和 `while`。

## 8. 函数

函数把一组操作包起来：

```lua
local function add(a, b)
    return a + b
end

return add(3, 4)
```

结果：

```text
(integer) 7
```

函数定义格式：

```lua
local function 函数名(参数1, 参数2)
    -- 操作
    return 结果
end
```

`return` 表示结束函数并把结果交回调用者。一个函数可以没有返回值，也可以返回多个值：

```lua
local function min_and_max(a, b)
    if a < b then
        return a, b
    end
    return b, a
end

return min_and_max(8, 3)
```

Redis 会把多个返回值作为数组发回客户端。

## 9. 表

表是 Lua 最重要的数据结构。它可以当数组，也可以当字典。

### 9.1 当数组使用

```lua
local fruits = {"apple", "banana", "orange"}
return fruits[1]
```

结果是 `"apple"`。

**Lua 的数组下标从 1 开始**，不是 C++ 的 0。因此：

```text
fruits[1] = "apple"
fruits[2] = "banana"
fruits[3] = "orange"
```

访问 `fruits[0]` 会得到 `nil`。

`#` 可以取得数组长度：

```lua
local fruits = {"apple", "banana", "orange"}
return #fruits
```

结果是 3。

添加元素：

```lua
local fruits = {"apple", "banana"}
table.insert(fruits, "orange")
return fruits[3]
```

结果是 `"orange"`。

### 9.2 当字典使用

```lua
local user = {
    name = "Tom",
    age = 20
}

return user.name
```

也可以用方括号：

```lua
return user["age"]
```

给已有表增加新字段：

```lua
local user = {}
user.name = "Tom"
user["age"] = 20
return user.name
```

访问不存在的字段会得到 `nil`。

### 9.3 表可以嵌套

```lua
local users = {
    {name = "Tom", age = 20},
    {name = "Jerry", age = 18}
}

return users[1].name
```

先取第 1 个表，再取它的 `name` 字段，结果是 `"Tom"`。

## 10. 函数中的局部变量与作用域

局部变量只在自己的块内有效：

```lua
local function test()
    local value = 10
    return value
end

return test()
```

在函数里用 `local` 创建的变量，函数结束后就看不到。函数外部的变量可以在函数内部读取：

```lua
local number = 10

local function double()
    return number * 2
end

return double()
```

初学阶段记住一条即可：普通变量尽量写 `local`，它能减少重名和互相覆盖。

## 11. Redis 为什么需要 Lua

现在你已经会 Lua 的基本条件判断，可以回到 Redis。

有些操作需要多条 Redis 命令一起完成。例如：

```text
读取 key
比较值
根据比较结果删除 key
```

如果客户端分别发送三条命令，其他客户端的命令可以插在中间，结果可能变化。

Redis 执行 Lua 脚本时，会把整个脚本当作一次连续执行的任务。在脚本运行期间，不会插入其他客户端发来的 Redis 命令。

这不是说 Lua 只能执行一条命令，而是说脚本内部可以执行多条 Redis 命令，但其他客户端看不到中间状态，也无法把命令插进来。

## 12. EVAL、KEYS 和 ARGV

`EVAL` 的完整格式：

```text
EVAL 脚本 key数量 key1 key2 ... 参数1 参数2 ...
```

例子：

```text
EVAL "return KEYS[1]" 1 mykey
```

结果：

```text
"mykey"
```

`1` 表示后面有一个 key。因为是第一个 key，所以脚本里用 `KEYS[1]`。

如果没有 key，只有普通参数：

```text
EVAL "return ARGV[1]" 0 hello
```

结果：

```text
"hello"
```

`0` 表示 key 的数量是 0，所以 `hello` 是第一个普通参数 `ARGV[1]`。

有多个 key 和参数时：

```text
EVAL "return {KEYS[1], KEYS[2], ARGV[1], ARGV[2]}" 2 key1 key2 value1 value2
```

对应关系：

```text
KEYS[1] = "key1"
KEYS[2] = "key2"
ARGV[1] = "value1"
ARGV[2] = "value2"
```

Lua 数组从 1 开始，所以这里仍然从 1 开始。

### 12.1 为什么用 KEYS 和 ARGV，不直接拼字符串

假设 key 是变化的，不推荐在 C++ 里拼：

```text
"return redis.call('get', '" + key + "')"
```

更清楚、更安全的做法是脚本保持固定：

```lua
return redis.call('get', KEYS[1])
```

调用时把 key 单独传入：

```text
EVAL "return redis.call('get', KEYS[1])" 1 lock:my_resource
```

同样，需要传入的数据放在 `ARGV`。这样脚本内容固定，Redis 也明确知道脚本会访问哪些 key。

## 13. 在 Lua 中调用 Redis：`redis.call`

`redis.call` 用来在脚本里调用 Redis 命令。

写入字符串：

```lua
return redis.call('set', KEYS[1], ARGV[1])
```

命令行：

```text
EVAL "return redis.call('set', KEYS[1], ARGV[1])" 1 demo:name Tom
```

会保存：

```text
demo:name = Tom
```

读取：

```lua
return redis.call('get', KEYS[1])
```

删除：

```lua
return redis.call('del', KEYS[1])
```

`redis.call` 的第一个参数是 Redis 命令名，后面是该命令需要的参数。参数数量必须和普通 Redis 命令一致。

### 13.1 `redis.call` 和 `redis.pcall`

区别在于 Redis 命令报错时：

- `redis.call`：让 Lua 错误返回给客户端。
- `redis.pcall`：把错误保存为一个表返回，脚本可以自行检查。

一般业务脚本可以直接用 `redis.call`，因为命令错误通常应该暴露出来。只有明确想捕获 Redis 命令错误时，才需要 `redis.pcall`。

## 14. Redis 返回值和 Lua 的转换

Redis 的回复类型和 Lua 类型不是完全一样，Redis 会自动转换。

常见情况：

| Redis 回复 | Lua 中看到的值 |
| --- | --- |
| 普通字符串 | Lua 字符串 |
| 整数 | Lua 数字 |
| 数组 | Lua 表 |
| 不存在的字符串，例如 GET 不存在的 key | `false` |
| 状态回复，例如 SET 返回 OK | 带状态信息的 Lua 表 |

最容易出错的是第一行和第四行。执行：

```lua
local value = redis.call('get', KEYS[1])
return type(value)
```

如果 key 存在，`type(value)` 返回 `"string"`。

如果 key 不存在，`redis.call('get', ...)` 在 Lua 中是 `false`，所以：

```lua
local value = redis.call('get', KEYS[1])
if value == false then
    return "missing"
end
return "exists"
```

`DEL` 是另一种情况。删除一个存在的 key 返回整数 1，删除不存在的 key 返回整数 0：

```lua
local removed = redis.call('del', KEYS[1])
return type(removed)
```

结果通常是 `"number"`。因此从 `DEL` 得到的 1 或 0 可以直接作为整数返回到 C++。

## 15. 返回值怎样变回客户端类型

脚本里写：

```lua
return 1
```

Redis 返回整数。

脚本里写：

```lua
return "hello"
```

Redis 返回字符串。

脚本里写：

```lua
return {1, 2, 3}
```

Redis 返回数组。

脚本里写：

```lua
return false
```

Redis 返回不存在的结果，类似空值。

脚本什么都不返回时，也类似空值。

在 C++ 中使用 redis++ 时，可以指定期望类型：

```cpp
long long result =
    redis.eval<long long>(script, {key}, {value});
```

因为脚本返回的是整数，所以用 `long long` 接收。

## 16. 为什么脚本是原子的

假设两个客户端同时操作同一把锁。

Redis 执行普通命令的顺序可能是：

```text
客户端 A 的命令
客户端 B 的命令
客户端 A 的下一条命令
客户端 B 的下一条命令
```

Redis 执行一个 Lua 脚本时，顺序是：

```text
客户端 A：EVAL [脚本里的第一条命令、第二条命令、第三条命令] 完成
客户端 B：之后的命令才能执行
```

因此脚本里的“读取、比较、删除”之间不会插入 B 的命令。

这种原子性不是数据库事务。它不提供自动回滚。如果脚本执行了第一步写入，后面某条命令报错，前面的写入不会自动撤销。所以脚本仍应保持简短、命令顺序清楚。

## 17. 从普通条件脚本到比较后删除

先读取当前值：

```lua
local current = redis.call('get', KEYS[1])
```

再比较它和参数：

```lua
if current == ARGV[1] then
    return redis.call('del', KEYS[1])
end
return 0
```

完整脚本：

```lua
local current = redis.call('get', KEYS[1])

if current == ARGV[1] then
    return redis.call('del', KEYS[1])
end

return 0
```

执行过程：

1. `GET KEYS[1]` 读出锁当前保存的令牌。
2. 和 `ARGV[1]` 比较。
3. 相等就执行 `DEL`，返回整数 1。
4. 不相等就跳过删除，返回整数 0。
5. key 不存在时，GET 得到 `false`，它与正常令牌不相等，所以也返回 0。

项目里的脚本为了紧凑写成另一种等价形式：

```lua
if redis.call('get', KEYS[1]) == ARGV[1] then
    return redis.call('del', KEYS[1])
else
    return 0
end
```

它没有先写 `local current`，而是直接在 `if` 条件里调用 GET。执行逻辑完全相同。

## 18. 为什么不能先 GET 再 DEL

假设客户端 A 的锁只剩很短时间，客户端 B 正在等待：

1. A 的锁 value 是 A。
2. A 执行 GET，确认 value 是自己。
3. 在 A 发送 DEL 前，锁到期。
4. B 获取新锁，value 变成 B。
5. A 发送 DEL，把 B 的锁删掉。

如果 GET、比较和 DEL 分别由客户端执行，中间就有时间窗口。

把它们写进一个 Lua 脚本后，Redis 整体执行脚本，其他客户端不能在 GET 和 DEL 之间插入 B 的获取操作，所以不会出现上述情况。

## 19. 直接动手实验

先创建一把测试锁：

```text
SET lock:manual owner-A NX PX 5000
```

返回 OK，表示创建成功。

再次执行：

```text
SET lock:manual owner-B NX PX 5000
```

因为 key 已存在，不会覆盖，返回空结果 `(nil)`。

用错误令牌运行比较删除脚本：

```text
EVAL "if redis.call('get', KEYS[1]) == ARGV[1] then return redis.call('del', KEYS[1]) else return 0 end" 1 lock:manual owner-B
```

返回：

```text
(integer) 0
```

读取锁：

```text
GET lock:manual
```

仍然是 `owner-A`。

用正确令牌：

```text
EVAL "if redis.call('get', KEYS[1]) == ARGV[1] then return redis.call('del', KEYS[1]) else return 0 end" 1 lock:manual owner-A
```

返回：

```text
(integer) 1
```

再次 GET 会得到空结果，表示锁已删除。

### 19.1 看剩余过期时间

```text
PTTL lock:manual
```

返回剩余毫秒数：

- 正数：还有多久过期。
- `-1`：key 存在，但没有设置过期时间。
- `-2`：key 不存在。

## 20. 用 Lua 写一个原子计数器

单独练习条件、数字转换和 `redis.call`：

```lua
local current = redis.call('get', KEYS[1])

if current == false then
    current = "0"
end

local number = tonumber(current)
number = number + 1

redis.call('set', KEYS[1], tostring(number))
return number
```

调用：

```text
EVAL "local current = redis.call('get', KEYS[1]); if current == false then current = '0' end; local number = tonumber(current); number = number + 1; redis.call('set', KEYS[1], tostring(number)); return number" 1 demo:counter
```

连续执行多次，每次返回的整数都会递增。

因为这个脚本整体执行，不会有两个客户端同时读到同一个旧值，再都写回相同的新值。

## 21. 常见错误

### 21.1 把数组下标写成 0

错误：

```lua
return KEYS[0]
```

Lua 数组从 1 开始，应写 `KEYS[1]`。

### 21.2 忘记写 `end`

```lua
if ARGV[1] == "ok" then
    return 1
```

`if`、`for`、`while`、函数定义都需要 `end`。缺少时 Redis 会返回 Lua 语法错误。

### 21.3 把 `~=` 写成 `!=`

Lua 的不相等运算符是：

```lua
a ~= b
```

### 21.4 认为数字 0 是假

Lua 中只有 `nil` 和 `false` 是假。下面会进入 if：

```lua
if 0 then
    return "zero is true in Lua"
end
```

### 21.5 GET 不存在的 key 后直接 `tonumber`

不存在的 key 返回 `false`，不是数字字符串。应该先判断：

```lua
local current = redis.call('get', KEYS[1])
if current == false then
    current = "0"
end
local number = tonumber(current)
```

### 21.6 把变量直接拼进脚本文本

key 和用户数据应放在 `KEYS` 和 `ARGV`。脚本本身保持固定，更容易阅读，也不容易产生注入问题。

### 21.7 认为 Lua 能防止业务超过租约时间

Lua 只让脚本内部的命令不被打断。如果 A 的锁过期，B 已合法拿到锁，A 即使不删除 Redis key，A 的业务代码也可能还在继续运行。

释放脚本解决“不要误删别人的锁”。它不自动解决业务执行时间超过 TTL 的问题。

## 22. 更进一步：EVALSHA

每次都把完整脚本放在 `EVAL` 里也可以工作。调用很频繁时，Redis 提供脚本缓存：

1. `SCRIPT LOAD` 把脚本保存到 Redis，返回 SHA1 字符串。
2. `EVALSHA <sha1>` 只发送摘要，Redis 找到对应脚本执行。
3. Redis 重启后缓存可能丢失，此时要重新加载脚本。

初学时不需要马上使用 `EVALSHA`。先看懂 `EVAL` 和脚本本身更重要。

## 23. Redis 脚本不要做长任务

Redis 执行脚本期间不能穿插其他客户端的命令，所以脚本太长会阻塞其他请求。

适合放进脚本的内容：

- 少量 GET、SET、DEL。
- 简单比较和条件判断。
- 短小的计数和状态更新。

不适合放进脚本的内容：

- 很大的循环。
- 扫描大量 key。
- 等待某个条件很久。
- 访问外部网络或文件。

## 24. 最后回到分布式锁

本项目获取锁不需要 Lua，因为这一条命令已经同时完成判断和写入：

```text
SET lock:my_resource <令牌> NX PX 10000
```

需要 Lua 的是释放：

```lua
if redis.call('get', KEYS[1]) == ARGV[1] then
    return redis.call('del', KEYS[1])
else
    return 0
end
```

C++ 通过：

```cpp
long long removed =
    _redis->eval<long long>(lua_script, {key}, {val});
```

传入锁 key 和令牌。返回 1 表示删除了自己的锁，返回 0 表示没有删除。

到这里，脚本里每个符号都能对应回基础概念：

- `KEYS[1]`：Lua 表的第 1 个元素，来自 EVAL 的 key 参数。
- `ARGV[1]`：Lua 表的第 1 个元素，来自 EVAL 的普通参数。
- `redis.call`：在 Lua 中执行 Redis 命令。
- `==`：比较字符串。
- `if ... then ... else ... end`：条件判断。
- `return`：把整数结果返回给 Redis 客户端。
