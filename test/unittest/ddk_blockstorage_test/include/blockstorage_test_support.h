/*
 * Copyright (C) 2026 HiHope Open Source Organization .
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#pragma once

#include <fcntl.h>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <securec.h>
#include <sys/mman.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <new>
#include <shared_mutex>
#include <string>
#include <utility>
#include <vector>

// 系统调用只在测试翻译单元中替换，真实模块源码和发布库不变。
namespace BlockStorageTest
{
struct Environment
{
    int nextFd = 20;
    std::map<int, std::shared_ptr<std::vector<uint8_t>>> files;
    std::map<void*, std::shared_ptr<std::vector<uint8_t>>> maps;
    bool failClose = false, failTruncate = false, failMap = false, failUnmap = false;
    bool failCopy = false, failZero = false;
    int closeCalls = 0;
};
inline Environment env;
inline void Reset()
{
    env = {};
}
inline int NewFd()
{
    int fd = env.nextFd++;
    env.files[fd] = std::make_shared<std::vector<uint8_t>>();
    return fd;
}

inline int Close(int fd)
{
    ++env.closeCalls;
    const bool existed = env.files.erase(fd) != 0;
    if (!existed || env.failClose)
    {
        errno = EBADF;
        return -1;
    }
    return 0;
}

inline int Truncate(int fd, off_t size)
{
    auto found = env.files.find(fd);
    if (env.failTruncate || found == env.files.end() || size < 0)
        return -1;
    found->second->resize(static_cast<size_t>(size));
    return 0;
}

inline void* Map(void*, size_t size, int, int, int fd, off_t)
{
    auto found = env.files.find(fd);
    if (env.failMap || found == env.files.end() || size > found->second->size())
        return MAP_FAILED;
    void* address = found->second->data();
    env.maps[address] = found->second;
    return address;
}
inline int Unmap(void* address, size_t)
{
    if (env.failUnmap)
        return -1;
    return env.maps.erase(address) ? 0 : -1;
}

inline errno_t Copy(void* to, size_t capacity, const void* from, size_t length)
{
    return env.failCopy ? 1 : ::memcpy_s(to, capacity, from, length);
}
inline errno_t Zero(void* to, size_t capacity, int value, size_t length)
{
    return env.failZero ? 1 : ::memset_s(to, capacity, value, length);
}

}  // namespace BlockStorageTest

// 先包含系统头，再拦截实现中的边界调用，避免改变系统声明。
#define close BlockStorageTest::Close
#define ftruncate BlockStorageTest::Truncate
#define mmap BlockStorageTest::Map
#define munmap BlockStorageTest::Unmap
#define memcpy_s BlockStorageTest::Copy
#define memset_s BlockStorageTest::Zero
