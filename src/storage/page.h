//
// Created by jz on 2025/12/8.
//

#pragma once
#include <cstdint>
#include <string>
#include <cstring>
#ifndef MINI_DB_PAGE_H
#define MINI_DB_PAGE_H

// ===============================
// Page：数据库的“页”
// - 固定大小：PAGE_SIZE 字节（例如 4KB）
// - 后续我们会在这块内存里存一条条记录（Row）
// ===============================
//
//
static const std::size_t PAGE_SIZE = 4096;
class Page {
    public:
        Page() {
            std::memset(data_, 0, PAGE_SIZE);
        }

        char* rawData() {
            return data_;
        };

        const char* rawData() const {
            return data_;
        }
        // ============================
        // 在页内读写 4 字节整数（int32）
        // ============================
        void writeInt(std::size_t offset, std::int32_t value) {
            if (offset + sizeof(std::int32_t) > PAGE_SIZE) {
                // 真实数据库会抛异常或记录错误，这里简化为直接返回
                return;
            }
            // 简单使用 memcpy：把 value 的 4 字节搬进来
            std::memcpy(data_ + offset, &value, sizeof(std::int32_t));
        }

        std::int32_t readInt(std::size_t offset) const {
            if (offset + sizeof(std::int32_t) > PAGE_SIZE) {
                return 0;
            }
            std::int32_t value = 0;
            std::memcpy(&value, data_ + offset, sizeof(std::int32_t));
            return value;
        }
        // ============================
        // 在页内写字符串：格式 = [长度(int32)] + [实际字节]
        // ============================
        void writeString(std::size_t offset, const std::string& value) {
            const std::size_t len = value.length();
            if (offset + sizeof(std::int32_t) + len > PAGE_SIZE) {
                // 放不下就直接返回（真实 DB 会有错误处理）
                return;
            }
            // 先写长度
            writeInt(offset, static_cast<std::int32_t>(len));
            // 再写内容
            std::memcpy(data_ + offset + sizeof(std::int32_t),
                        value.data(),
                        len);
        }

        std::string readString(std::size_t offset) const {
            if (offset + sizeof(std::int32_t) > PAGE_SIZE) {
                return "";
            }
            std::int32_t len = readInt(offset);
            if (len < 0 || offset + sizeof(std::int32_t) + static_cast<std::size_t>(len) > PAGE_SIZE) {
                return "";
            }
            return std::string(data_ + offset + sizeof(std::int32_t),
                           data_ + offset + sizeof(std::int32_t) + len);
        }


private:
    // 底层字节数组，固定大小的一页
    char data_[PAGE_SIZE];



};


#endif //MINI_DB_PAGE_H