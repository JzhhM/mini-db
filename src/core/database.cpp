//
// Created by jz on 2025/12/4.
//

#include "core/database.h"

#include <fstream>
#include <iostream>

Database::Database(const std::string& filename)
    : store_(),
      storageEngine_(std::make_unique<PlainTextStorageEngine>(filename)),
      tableStorage_(filename + ".tables"),   // 表数据文件：如 data.db.tables
      tables_() {
    // 从文件加载 KV 数据到 store_
    storageEngine_->load(store_);

    tableStorage_.load(tables_);
}

Database::~Database() {
    try {
        storageEngine_->save(store_);
    } catch (...) {
        std::cerr << "[ERROR] 保存数据时出现异常" << std::endl;
    }

    try {
        tableStorage_.save(tables_);
    } catch (...) {
        std::cerr << "[ERROR] 保存表数据时出现异常" << std::endl;
    }
}

void Database::set(const std::string &key, const std::string &value) {
    store_[key] = value;
}

bool Database::get(const std::string &key, std::string &outValue) const {
    auto it = store_.find(key);
    if (it == store_.end()) {
        return false;
    }
    outValue = it->second;
    return true;
}
bool Database::del(const std::string &key) {
    return store_.erase(key) > 0;
}
const std::unordered_map<std::string, std::string>& Database::all() const {
    return store_;
}

// ======================= 表相关 API 实现 =======================
bool Database::createTable(const std::string &tableName, const std::vector<ColumnDef> &columns, std::string &errorMsg) {
    if (tables_.contains(tableName)) {
        errorMsg = "表已存在: " + tableName;
        return false;
    }
    if (columns.empty()) {
        errorMsg = "列定义不能为空";
        return false;
    }
    // 2. 简单校验列名是否为空
    for (const auto& c : columns) {
        if (c.name.empty()) {
            errorMsg = "存在空的列名";
            return false;
        }
    }

    // 3. 创建表并加入 map
    Table table(tableName, columns);
    tables_.emplace(tableName, std::move(table));
    return true;
}

bool Database::insertIntoTable(const std::string& tableName,
                               const std::vector<std::string>& values,
                               std::string& errorMsg) {
    auto it = tables_.find(tableName);
    if (it == tables_.end()) {
        errorMsg = "表不存在: " + tableName;
        return false;
    }

    Table& table = it->second;
    return table.insertRow(values, errorMsg);
}

const Table* Database::getTable(const std::string& tableName) const {
    auto it = tables_.find(tableName);
    if (it == tables_.end()) {
        return nullptr;
    }
    return &it->second;
}

std::vector<std::string> Database::listTableNames() const {
    std::vector<std::string> names;
    names.reserve(tables_.size());
    for (const auto& pair : tables_) {
        // pair.first 是表名
        names.push_back(pair.first);
    }
    return names;
}
