//
// Created by jz on 2025/12/5.
//

#include "table_storage.h"
#include <fstream>
#include <sstream>
#include  <iostream>
#include  <vector>
#include <algorithm>

static const int TYPE_INT = 1;
static const int TYPE_STRING = 2;

static std::string toLower(const std::string& s) {
    std::string res = s;
    std::transform(res.begin(), res.end(), res.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return res;
}

// 解析字符串到 ColumnType
// Java 对照：boolean parseColumnType(String s, ColumnType[] out)
static bool parseColumnType(const std::string& s, ColumnType& outType) {
    std::string lower = toLower(s);
    if (lower == "int") {
        outType = ColumnType::INT;
        return true;
    } else if (lower == "string") {
        outType = ColumnType::STRING;
        return true;
    }
    return false;
}

// 构造函数：保存文件名
TableStorageManager::TableStorageManager(const std::string& filename)
    : filename_(filename) {
}

void TableStorageManager::load(TableMap& tables) {
    std::ifstream file(filename_);
    if (!file.is_open()) {
        // 新库/没有表文件时属于正常情况
        std::cerr << "[INFO] 表数据文件不存在，将从空表开始: " << filename_ << "\n";
        return;
    }
    tables.clear();

    std::string line;
    std::string currentTableName;
    std::vector<ColumnDef> currentColumns;
    std::vector<Row> currentRows;

    auto flushCurrentTable = [&]() {
        // lambda：把当前解析到的 tableName/columns/rows 放进 map
        // Java 对照：Runnable/匿名内部类
        if (currentTableName.empty() || currentColumns.empty()) {
            return;
        }
        Table table(currentTableName, currentColumns);
        std::string err;
        for (const auto& r : currentRows) {
            // 这里用 insertRow 做一次“二次校验”，文件不合法也能被检测出来
            if (!table.insertRow(r.values, err)) {
                std::cerr << "[WARN] 加载表 " << currentTableName
                          << " 时行数据不合法: " << err << "\n";
            }
        }
        tables.emplace(currentTableName, std::move(table));
    };

    while (std::getline(file, line)) {
        if (line.empty()) {
            // 空行：认为是表之间的分隔，可以忽略
            continue;
        }

        // 判断是否是 "TABLE " 开头
        if (line.rfind("TABLE ", 0) == 0) {
            // 先把上一张表刷进 map
            flushCurrentTable();

            // 解析表名：从 "TABLE " 后面的部分开始
            currentTableName = line.substr(std::string("TABLE ").size());
            currentColumns.clear();
            currentRows.clear();
        }
        // 判断是否是 "COLUMNS " 开头
        else if (line.rfind("COLUMNS ", 0) == 0) {
            // 解析列定义：COLUMNS 后面是一串 name:type
            std::string colsPart = line.substr(std::string("COLUMNS ").size());
            std::istringstream iss(colsPart);
            std::string token;
            currentColumns.clear();

            while (iss >> token) {
                std::size_t pos = token.find(':');
                if (pos == std::string::npos) {
                    std::cerr << "[WARN] 无效列定义（忽略）: " << token << "\n";
                    continue;
                }
                std::string colName = token.substr(0, pos);
                std::string typeStr = token.substr(pos + 1);
                ColumnType type;
                if (!parseColumnType(typeStr, type)) {
                    std::cerr << "[WARN] 不支持的列类型（忽略该列）: " << typeStr << "\n";
                    continue;
                }
                currentColumns.push_back(ColumnDef{colName, type});
            }
        }
        // 判断是否是以 "ROW" 开头（允许 "ROW\t..."）
        else if (line.rfind("ROW", 0) == 0) {
            // 解析这一行的各个值
            std::istringstream iss(line);
            std::string rowTag;
            iss >> rowTag;  // 读取 "ROW"

            Row row;
            std::string value;
            while (iss >> value) {
                row.values.push_back(value);
            }
            // 注意：这里不检查列数量，后面 flushCurrentTable 会再用 insertRow 校验
            currentRows.push_back(std::move(row));
        }
        else {
            // 其他未知行，直接忽略即可
            std::cerr << "[WARN] 未知表存储行（忽略）: " << line << "\n";
        }
    }

    // 文件结束，把最后一张表刷进去
    flushCurrentTable();

    std::cerr << "[INFO] 已从文件加载表数据: " << filename_ << "\n";
}

// ----------------------------------------------------------------------
// 保存所有表到文件（覆盖写）
// ----------------------------------------------------------------------
void TableStorageManager::save(const TableMap& tables) {
    std::ofstream out(filename_, std::ios::trunc);
    if (!out.is_open()) {
        std::cerr << "[ERROR] 无法写入表数据文件: " << filename_ << "\n";
        return;
    }

    // 遍历每一张表
    for (const auto& pair : tables) {
        const std::string& tableName = pair.first;
        const Table& table = pair.second;

        // 1. 表头：TABLE <name>
        out << "TABLE " << tableName << "\n";

        // 2. 列定义：COLUMNS col:type col:type ...
        out << "COLUMNS ";
        const auto& cols = table.columns();
        for (std::size_t i = 0; i < cols.size(); ++i) {
            const auto& c = cols[i];
            out << c.name << ":" << columnTypeToString(c.type);
            if (i + 1 < cols.size()) {
                out << " ";
            }
        }
        out << "\n";

        // 3. 行数据：ROW v1 v2 v3 ...
        const auto& rows = table.rows();
        for (const auto& row : rows) {
            out << "ROW";
            for (const auto& v : row.values) {
                out << " " << v;
            }
            out << "\n";
        }

        // 4. 表之间加一个空行
        out << "\n";
    }

    std::cerr << "[INFO] 表数据已保存到文件: " << filename_ << "\n";
}

size_t TableStorage::writeRowToPage(Page &page, size_t offset, const Row &row, const std::vector<ColumnDef> &columns) {
    size_t colCount = columns.size();
    //[列数量:4字节][列1类型:4字节][列1值:N字节][列2类型][列2值]...
    page.writeInt(offset, static_cast<int32_t>(colCount));
    offset += 4;

    for (size_t i = 0; i < colCount; ++i) {
        ColumnType t = columns[i].type;
        const std::string& v = row.values[i];

        // 类型标记
        int32_t typeCode = (t == ColumnType::INT) ? TYPE_INT : TYPE_STRING;
        page.writeInt(offset, typeCode);
        offset += 4;
        std::cout << std::endl;
        if (t == ColumnType::INT) {
            int32_t iv = std::stoi(v);
            page.writeInt(offset, iv);
            offset += 4;
        } else if (t == ColumnType::STRING) {
            page.writeString(offset, v);
            offset += 4 + v.size();
        }
    }
    return offset;
}

size_t TableStorage::readRowFromPage(const Page &page,
                                     size_t offset,
                                     Row &outRow,
                                     const std::vector<ColumnDef> &columns) {
    size_t colCount = page.readInt(offset);
    offset += 4;

    outRow.values.resize(colCount);

    for (size_t i = 0; i < colCount; ++i) {
        int32_t typeCode = page.readInt(offset);
        offset += 4;

        if (typeCode == TYPE_INT) {
            int32_t v = page.readInt(offset);
            offset += 4;
            outRow.values[i] = std::to_string(v);
        } else if (typeCode == TYPE_STRING) {
            std::string s = page.readString(offset);
            offset += 4 + s.size();
            outRow.values[i] = s;
        }
    }
    return offset;
}

std::size_t TableStorage::calcRowSize(const Row& row, const std::vector<ColumnDef>& columns) {
    std::size_t colCount = columns.size();
    std::size_t size = 0;

    // 「列数量」本身：4 字节
    size += 4;

    for (std::size_t i = 0 ; i < colCount ; ++i) {
        ColumnType t = columns[i].type;
        const std::string& v = row.values[i];

        // 每一列前面都有 4 字节的类型标记
        size += 4;

        if (t == ColumnType::INT) {
            // INT：直接存一个 int32 -> 4 字节
            size += 4;
        } else {
            // STRING：4 字节长度 + 内容本身
            size += 4 + v.size();
        }
        return size;
    }
}

