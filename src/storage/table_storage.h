//
// Created by jz on 2025/12/5.
//
#pragma once
#include <cstddef>
#include <unordered_map>

#include "storage/page.h"
#include "core/table.h"
#ifndef MINI_DB_TABLE_STORAGE_H
#define MINI_DB_TABLE_STORAGE_H
using TableMap = std::unordered_map<std::string, Table>;

// =========================
// TableStorage：负责 Row 的持久化
// - Row → Page 序列化
// - Page → Row 反序列化
// - 写入磁盘（append 或覆盖）
// =========================
class TableStorage {
public:
    static size_t writeRowToPage(Page& page, size_t offset, const Row& row, const std::vector<ColumnDef>& columns);
    static size_t readRowFromPage(const Page& page,size_t offset,Row& outRow,const std::vector<ColumnDef>& columns);
    // 计算一行序列化后需要的字节数
    static std::size_t calcRowSize(const Row& row,
                                   const std::vector<ColumnDef>& columns);
};

class TableStorageManager {
    public:
        explicit TableStorageManager(const std::string& filename);
        void load(TableMap& tables);
        void save(const TableMap& tables);
    private:
        std::string filename_;
};


#endif //MINI_DB_TABLE_STORAGE_H