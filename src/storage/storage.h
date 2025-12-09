//
// IStorageEngine —— 存储引擎接口（抽象类）
// Created by jz on 2025/12/4.
//
#pragma once
#include <string>
#include <unordered_map>
#ifndef MINI_DB_STORAGE_H
#define MINI_DB_STORAGE_H
using KvStore =std::unordered_map<std::string, std::string>;

// ======================================================================
// IStorageEngine —— 存储引擎接口（抽象类）
// ======================================================================
class IStorageEngine {
    public:
        virtual ~IStorageEngine() = default;
        virtual void load(KvStore& store) = 0;
        virtual void save(const KvStore& store) = 0;
};

// ======================================================================
// PlainTextStorageEngine —— 文本文件实现
// 实现格式：每行 key\tvalue\n
// 这是当前版本的具体实现，后续你可以再做二进制版、WAL 版等等。
// ======================================================================
class PlainTextStorageEngine : public IStorageEngine {
public:
    explicit PlainTextStorageEngine(const std::string& filename);
    void load(KvStore& store) override;
    void save(const KvStore& store) override;
private:
    std::string filename_;
};


#endif //MINI_DB_STORAGE_H