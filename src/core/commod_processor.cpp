//
// Created by jz on 2025/12/4.
//

#include "commod_processor.h"
#include "database.h"
#include "iostream"
#include "sstream"
#include "algorithm"
#include "sql/sql_parser.h"

CommandProcessor::CommandProcessor(Database& db)
    : db_(&db) {}

// 把字符串转小写，方便做不区分大小写的比较
static std::string toLower(const std::string& s) {
    std::string res = s;
    std::transform(res.begin(), res.end(), res.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return res;
}

// 把 "int"/"string" 转成 ColumnType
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

bool CommandProcessor::processLine(const std::string& line) {
    if (line.empty()) {
        return true;
    }

    std::istringstream iss(line);
    std::string cmd;

    iss >> cmd;
    std::string cmdLower = toLower(cmd);

    // ===================== 表相关命令 =====================

    // CREATE_TABLE user id:int name:string age:int
    if (cmdLower == "create_table") {
        std::string tableName;
        iss >> tableName;
        if (tableName.empty()) {
            std::cout << "用法: CREATE_TABLE <table_name> col:type col:type ...\n";
            return true;
        }

        std::vector<ColumnDef> columns;
        std::string colDefStr;

        // 依次读取剩下的 "name:type"
        while (iss >> colDefStr) {
            std::size_t pos = colDefStr.find(':');
            if (pos == std::string::npos) {
                std::cout << "无效列定义: " << colDefStr
                          << "，必须是 name:type 形式，例如 id:int\n";
                return true;
            }

            std::string colName = colDefStr.substr(0, pos);
            std::string typeStr = colDefStr.substr(pos + 1);

            ColumnType type;
            if (!parseColumnType(typeStr, type)) {
                std::cout << "不支持的列类型: " << typeStr
                          << "，目前支持 int / string\n";
                return true;
            }

            ColumnDef def{colName, type};
            columns.push_back(def);
        }

        if (columns.empty()) {
            std::cout << "必须至少指定一列\n";
            return true;
        }

        std::string errorMsg;
        if (!db_->createTable(tableName, columns, errorMsg)) {
            std::cout << "创建表失败: " << errorMsg << "\n";
        } else {
            std::cout << "OK\n";
        }
    }
    else if (cmdLower == "sql") {
        std::string sql;
        std::getline(iss, sql);
        if (!sql.empty() && sql[0] == ' ') {
            sql.erase(0,1); // 去掉前导空格
        }

        if (sql.empty()) {
            std::cout << "用法: SQL <完整 SQL 语句>\n";
            return true;
        }

        SqlParser parser(sql);
        std::string errorMsg;
        auto stmt = parser.parse(errorMsg);
        if (!stmt) {
            std::cout << "SQL 解析错误: " << errorMsg << "\n";
            return true;
        }
        if (!executeSql(*db_, *stmt, errorMsg)) {
            std::cout << "SQL 执行错误: " << errorMsg << "\n";
        }
        // 成功情况下：executeSql 已经输出了 OK 或 SELECT 结果
        return true;

    }

    // INSERT user 1 Tom 18
    else if (cmdLower == "insert") {
        std::string tableName;
        iss >> tableName;
        if (tableName.empty()) {
            std::cout << "用法: INSERT <table_name> v1 v2 v3 ...\n";
            return true;
        }

        std::vector<std::string> values;
        std::string v;
        while (iss >> v) {
            values.push_back(v);
        }

        if (values.empty()) {
            std::cout << "INSERT 需要至少一个值\n";
            return true;
        }

        std::string errorMsg;
        if (!db_->insertIntoTable(tableName, values, errorMsg)) {
            std::cout << "插入失败: " << errorMsg << "\n";
        } else {
            std::cout << "OK\n";
        }
    }
    // SELECT_ALL user
    else if (cmdLower == "select_all") {
        std::string tableName;
        iss >> tableName;
        if (tableName.empty()) {
            std::cout << "用法: SELECT_ALL <table_name>\n";
            return true;
        }

        const Table* table = db_->getTable(tableName);
        if (!table) {
            std::cout << "表不存在: " << tableName << "\n";
            return true;
        }

        const auto& cols = table->columns();
        const auto& rows = table->rows();

        // 打印表头
        std::cout << "Table: " << tableName << "\n";
        for (const auto& c : cols) {
            std::cout << c.name << "(" << columnTypeToString(c.type) << ")\t";
        }
        std::cout << "\n";

        // 打印行
        for (const auto& row : rows) {
            for (const auto& val : row.values) {
                std::cout << val << "\t";
            }
            std::cout << "\n";
        }
    }
    else if (cmdLower == "select_where") {
        std::string tableName;
        std::string columnName;
        std::string expectedValue;
        iss >> tableName >> columnName >> expectedValue;
        if (tableName.empty() || columnName.empty() || expectedValue.empty()) {
            std::cout << "用法: SELECT_WHERE <table_name> <column_name> <value>\n";
            return true;
        }
        const Table* table = db_->getTable(tableName);
        if (!table) {
            std::cout << "表不存在: " << tableName << "\n";
            return true;
        }
        const auto& cols = table->columns();
        const auto& rows = table->rows();

        // 1. 先找到列名对应的列下标
        int colIndex = -1;  // 用 int 表示下标，找不到保持 -1
        for (std::size_t i = 0; i < cols.size(); ++i) {
            // size_t 是无符号整数类型，用于数组下标
            // Java 对比：for (int i = 0; i < cols.size(); i++)
            if (cols[i].name == columnName) {
                colIndex = static_cast<int>(i);
                break;
            }
        }
        if (colIndex == -1) {
            std::cout << "列不存在: " << columnName << "\n";
            return true;
        }

        // 2. 打印表头（和 SELECT_ALL 一样）
        std::cout << "Table: " << tableName
                  << "  WHERE " << columnName << " = " << expectedValue << "\n";
        for (const auto& c : cols) {
            std::cout << c.name << "(" << columnTypeToString(c.type) << ")\t";
        }
        std::cout << "\n";

        // 3. 逐行扫描，输出满足条件的行
        for (const auto& row : rows) {
            // 取出该行对应列的值
            if (colIndex < 0 || static_cast<std::size_t>(colIndex) >= row.values.size()) {
                // 理论上不会发生，保险起见做一下边界检查
                continue;
            }
            const std::string& actualValue = row.values[static_cast<std::size_t>(colIndex)];
            if (actualValue == expectedValue) {    // 字符串相等比较
                for (const auto& val : row.values) {
                    std::cout << val << "\t";
                }
                std::cout << "\n";
            }
        }
    } else if (cmdLower == "list_tables") {
        auto names = db_->listTableNames();
        if (names.empty()) {
            std::cout << "(no tables)\n";
        } else {
            std::cout << "Tables:\n";
            for (const auto& name : names) {
                std::cout << "  " << name << "\n";
            }
        }
    }  else if (cmdLower == "describe") {
        std::string tableName;
        iss >> tableName;
        if (tableName.empty()) {
            std::cout << "用法: DESCRIBE <table_name>\n";
            return true;
        }

        const Table* table = db_->getTable(tableName);
        if (!table) {
            std::cout << "表不存在: " << tableName << "\n";
            return true;
        }

        const auto& cols = table->columns();
        std::cout << "Table: " << tableName << "\n";
        std::cout << "Columns:\n";
        for (const auto& c : cols) {
            std::cout << "  " << c.name << "  " << columnTypeToString(c.type) << "\n";
        }
    }
    // ===================== 原有 KV 命令 =====================
    else if (cmdLower == "set") {
        std::string key;
        iss >> key ;
        if (key.empty()) {
            std::cout << "用法: SET <key> <value>\n";
            return true;
        }
        std::string value;
        std::getline(iss, value);
        if (!value.empty() && value[0] == ' ') {
            value.erase(0, 1);
        }
        if (value.empty()) {
            std::cout << "用法: SET <key> <value>\n";
            return true;
        }
        db_->set(key, value);
        std::cout << "OK\n";
    }
    else if (cmdLower == "get") {
        std::string key;
        iss >> key;
        if (key.empty()) {
            std::cout << "用法: GET <key>\n";
            return true;
        }
        std :: string value;
        if (db_->get(key, value)) {
            std::cout << value << "\n";
        } else {
            std::cout << "(nil)\n";
        }
    }
    else if (cmdLower == "del") {
        std::string key;
        iss >> key;

        if (key.empty()) {
            std::cout << "用法: DEL <key>\n";
            return true;
        }

        bool removed = db_->del(key);
        // 输出 1 or 0，类似 Redis 的 DEL 命令行为
        std::cout << (removed ? "1\n" : "0\n");
    }
    else if (cmdLower == "keys") {
        const auto& all = db_->all();
        if (all.empty()) {
            std::cout << "(empty)\n";
        } else {
            for (const auto& pair : all) {
                std::cout << pair.first << "\n";
            }
        }
    }
    else if (cmdLower == "help") {
        std::cout << "支持的命令:\n"
                  << "  KV 模式:\n"
                  << "    SET <key> <value>\n"
                  << "    GET <key>\n"
                  << "    DEL <key>\n"
                  << "    KEYS\n"
                  << "  表模式:\n"
                  << "    CREATE_TABLE <table_name> col:type col:type ...\n"
                  << "    LIST_TABLES\n"
                  << "    DESCRIBE <table_name>\n"
                  << "    INSERT <table_name> v1 v2 v3 ...\n"
                  << "    SELECT_ALL <table_name>\n"
                  << "    SELECT_WHERE <table_name> <column_name> <value>\n"
                  << "  SQL 模式:\n"
                  << "    SQL <完整 SQL 语句>\n"
                  << "      例如: SQL CREATE TABLE user (id INT, name STRING);\n"
                  << "            SQL INSERT INTO user VALUES (1, 'Tom');\n"
                  << "            SQL SELECT * FROM user WHERE id = 1;\n"
                  << "  其他:\n"
                  << "    HELP\n"
                  << "    EXIT / QUIT\n";
    }
    else if (cmdLower == "exit" || cmdLower == "quit") {
        return false;  // 返回 false，表示需要退出 REPL
    }
    else {
        std::cout << "未知命令: " << cmd << "\n";
    }
    return true;
}