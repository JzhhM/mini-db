#pragma once
//
//  负责数据+持久化
//  Created by jz on 2025/12/4.
//

#ifndef MINI_DB_DATABASE_H
#define MINI_DB_DATABASE_H
#include <string>
#include <unordered_map>
#include <memory>
#include <vector>
#include "storage/storage.h"
#include "core/table.h"
#include "storage/table_storage.h"
using KvStore = std::unordered_map<std::string, std::string>;
class Database {
public:
    explicit Database(const std::string& path);
    ~Database();
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    // =================kv API
    void set(const std::string& key, const std::string& value);
    bool get(const std::string& key, std::string& outValue) const;
    bool del(const std::string& key);
    const KvStore& all() const;

    // =================table API
    bool createTable(const std::string& tableName,
        const std::vector<ColumnDef>& columns,
        std::string& errorMessage);

    bool insertIntoTable(const std::string& tableName,
        const std::vector<std::string>& values,
        std::string& errorMessage);

    const Table* getTable(const std::string& tableName) const;

    std::vector<std::string> listTableNames() const;

private:
    // 数据落盘文件名
    KvStore store_;
    std::unique_ptr<IStorageEngine> storageEngine_;

    // 新增：表存储管理器（所有表共享同一个文件）
    TableStorageManager tableStorage_;

    // 表名 -> Table 对象（内存结构）
    TableMap tables_;
};


#endif //MINI_DB_DATABASE_H