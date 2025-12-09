//
// Created by jz on 2025/12/4.
//
#pragma once
#ifndef MINI_DB_TABLE_H
#define MINI_DB_TABLE_H

#include <memory>
#include <string>
#include <vector>

#include "storage/file_manager.h"

enum class ColumnType {
    INT,
    STRING
};

std::string columnTypeToString(ColumnType type);


// 列定义：一列包含“列名 + 类型”
struct ColumnDef {
    std::string name;
    ColumnType type;
};

// 一行数据：内部用字符串数组存储各列的值
struct Row {
    std::vector<std::string> values;
};

class Table {
public:
    Table() = default;
    Table(const std::string& name, const std::vector<ColumnDef>& columns);

    bool insertRow(const std::vector<std::string>& values, std::string& errorMsg);
    // 获取表名
    const std::string& name() const;

    // 获取列定义列表
    const std::vector<ColumnDef>& columns() const;

    // 获取所有行
    const std::vector<Row>& rows() const;

    std::vector<Row>& rowsMutable();
private:
    std::string name_;
    std::vector<ColumnDef> columns_;
    std::vector<Row> rows_;
    std::string dataFilename_;
    std::unique_ptr<FileManager> fileManager_;
    std::size_t pageCount_ = 0;
    void initStorageFile();
    //从 .tbl 文件加载所有行到 rows_
    void loadRowsFromDisk();
};

#endif //MINI_DB_TABLE_H