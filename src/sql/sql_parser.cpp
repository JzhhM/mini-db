//
// Created by jz on 2025/12/5.
//

#include "sql_parser.h"
#include "core/database.h"
#include "cctype"
#include <iostream>
#include <algorithm>

// 转换大写
static std::string toUpper(const std::string& s) {
    std::string res = s;
    std::transform(res.begin(), res.end(), res.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return res;
}

// 转换运算符
static bool parseCompareOp(TokenType t, CompareOp& op) {
    switch (t) {
        case TokenType::EQUAL:
            op = CompareOp::EQ;
            return true;
        case TokenType::NOT_EQUAL:
            op = CompareOp::NE;
            return true;
        case TokenType::LT:
            op = CompareOp::LT;
            return true;
        case TokenType::LE:
            op = CompareOp::LE;
            return true;
        case TokenType::GT:
            op = CompareOp::GT;
            return true;
        case TokenType::GE:
            op = CompareOp::GE;
            return true;
        default:
            return false;
    }
}

// 判断字符串是否是整数
static bool isIntegerString(const std::string& s) {
    if (s.empty()) return false;
    std::size_t i = 0;
    if (s[0] == '+' || s[0] == '-') {
        i++;
        if (i == s.size()) return false;
    }
    for (; i < s.size(); ++i) {
        if (!std::isdigit(static_cast<unsigned char>(s[i]))) {
            return false;
        }
    }
    return true;
}

// 按列类型做比较运算
//   - 对 INT 列：按整数比较
//   - 对 STRING 列：按字符串比较
// Java 类比：boolean matchCondition(String actual, String expected, ColumnType type, CompareOp op)
static bool matchCondition(const std::string& actual,
                           const std::string& expected,
                           ColumnType colType,
                           CompareOp op) {
    // 先把比较结果统一到一个 int cmp：
    //   cmp < 0  => actual < expected
    //   cmp == 0 => actual == expected
    //   cmp > 0  => actual > expected
    int cmp = 0;

    if (colType == ColumnType::INT &&
        isIntegerString(actual) &&
        isIntegerString(expected)) {
        // 数值比较
        long long a = std::stoll(actual);   // Java 对照：Long.parseLong
        long long b = std::stoll(expected);
        if (a < b) cmp = -1;
        else if (a > b) cmp = 1;
        else cmp = 0;
        } else {
            // 字符串比较（字典序，对应 Java 的 s1.compareTo(s2)）
            if (actual < expected) cmp = -1;
            else if (actual > expected) cmp = 1;
            else cmp = 0;
        }

    switch (op) {
        case CompareOp::EQ: return cmp == 0;
        case CompareOp::NE: return cmp != 0;
        case CompareOp::LT: return cmp < 0;
        case CompareOp::LE: return cmp <= 0;
        case CompareOp::GT: return cmp > 0;
        case CompareOp::GE: return cmp >= 0;
        default: return false;
    }
}

SqlLexer::SqlLexer(const std::string& sql) : sql_(sql), pos_(0)
{

}

void SqlLexer::skipWhitespace() {
    while (pos_<sql_.size() && std::isspace(static_cast<unsigned char>(sql_[pos_]))) {
        ++pos_;
    }
}

char SqlLexer::peekChar() const {
    if (pos_ >= sql_.size()) {
        return '\0';
    }
    return sql_[pos_];
}

char SqlLexer::getChar() {
    if (pos_ >= sql_.size()) {
        return '\0';
    }
    return sql_[pos_++];
}

Token SqlLexer::nextToken() {
    skipWhitespace();
    if (pos_ >= sql_.size()) {
        return {TokenType::END_OF_INPUT, ""};
    }
    char c = peekChar();

    // 1) 标识符 / 关键字：以字母或下划线开头，后面可以跟字母、数字、下划线
    if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
        std::string text;
        text.push_back(getChar());
        while (pos_ < sql_.size()) {
            char ch = peekChar();
            if (std::isalnum(static_cast<unsigned char>(ch)) || ch == '_') {
                text.push_back(getChar());
            } else {
                break;
            }
        }
        return {TokenType::IDENT, text};
    }
    // 2) 数字字面量（简单版，只解析连续数字）
    if (std::isdigit(static_cast<unsigned char>(c))) {
        std::string text;
        while (pos_ < sql_.size() && std::isdigit(static_cast<unsigned char>(peekChar()))) {
            text.push_back(getChar());
        }
        return {TokenType::INT_LITERAL, text};
    }

    // 3) 字符串字面量：'xxx'，不支持转义，这是教学版简化
    if (c == '\'') {
        getChar(); // 吃掉开头的 '
        std::string text;
        while (pos_ < sql_.size()) {
            char ch = getChar();
            if (ch == '\'') {
                break; // 结束
            }
            text.push_back(ch);
        }
        return {TokenType::STRING_LITERAL, text};
    }
    // 4) 比较运算符（需要看两个字符）
    if (c == '<') {
        getChar(); // 吃掉 '<'
        if (peekChar() == '=') {
            getChar();
            return {TokenType::LE, "<="};
        } else if (peekChar() == '>') {
            getChar();
            return {TokenType::NOT_EQUAL, "<>"};  // SQL 风格不等于
        }
        return {TokenType::LT, "<"};
    }

    if (c == '>') {
        getChar(); // 吃掉 '>'
        if (peekChar() == '=') {
            getChar();
            return {TokenType::GE, ">="};
        }
        return {TokenType::GT, ">"};
    }

    if (c == '!') {
        getChar(); // 吃掉 '!'
        if (peekChar() == '=') {
            getChar();
            return {TokenType::NOT_EQUAL, "!="};
        }
        // 单独的 '!' 暂时不支持，忽略
        std::cerr << "[WARN] SQL 解析时遇到未知字符 '!'\n";
        return nextToken();
    }

    // 5) 单字符符号
    switch (c) {
        case '*':
            getChar();
            return {TokenType::STAR, "*"};
        case ',':
            getChar();
            return {TokenType::COMMA, ","};
        case '(':
            getChar();
            return {TokenType::LPAREN, "("};
        case ')':
            getChar();
            return {TokenType::RPAREN, ")"};
        case '=':
            getChar();
            return {TokenType::EQUAL, "="};
        case ';':
            getChar();
            return {TokenType::SEMICOLON, ";"};
        default:
            // 对于未知字符，直接吃掉并“忽略”，避免卡死
            std::cerr << "[WARN] SQL 解析时遇到未知字符: " << c << "\n";
            getChar();
            return nextToken();
    }
}

SqlParser::SqlParser(const std::string& sql)
    : lexer_(sql) {
    current_ = lexer_.nextToken();
}

Token SqlParser::next() {
    current_ = lexer_.nextToken();
    return current_;
}

bool SqlParser::match(TokenType type) {
    if (current_.type == type) {
        next();
        return true;
    }
    return false;
}

std::unique_ptr<SqlStatement> SqlParser::error(const std::string& msg, std::string& errorMsg) {
    errorMsg = msg;
    return nullptr;
}

// 解析入口
std::unique_ptr<SqlStatement> SqlParser::parse(std::string& errorMsg) {
    return parseStatement(errorMsg);
}

// 根据第一个关键字判断语句类型
std::unique_ptr<SqlStatement> SqlParser::parseStatement(std::string& errorMsg) {
    if (current_.type != TokenType::IDENT) {
        return error("SQL 语句必须以关键字开头，例如 CREATE / INSERT / SELECT", errorMsg);
    }

    std::string kw = toUpper(current_.text);

    if (kw == "CREATE") {
        return parseCreateTable(errorMsg);
    } else if (kw == "INSERT") {
        return parseInsert(errorMsg);
    } else if (kw == "SELECT") {
        return parseSelect(errorMsg);
    } else if (kw == "DELETE") {
        return parseDelete(errorMsg);
    } else if (kw == "UPDATE") {
        return parseUpdate(errorMsg);
    } else {
        return error("暂不支持的 SQL 语句类型: " + current_.text, errorMsg);
    }
}

// 解析一个标识符（表名/列名）
bool SqlParser::parseIdentifier(std::string& out, std::string& errorMsg) {
    if (current_.type != TokenType::IDENT) {
        errorMsg = "期待一个标识符（表名或列名），实际是: " + current_.text;
        return false;
    }
    out = current_.text;
    next();
    return true;
}

// 解析列类型（INT / STRING）
bool SqlParser::parseColumnType(ColumnType& out, std::string& errorMsg) {
    if (current_.type != TokenType::IDENT) {
        errorMsg = "期待一个类型名（INT / STRING），实际是: " + current_.text;
        return false;
    }
    std::string typeName = toUpper(current_.text);
    if (typeName == "INT") {
        out = ColumnType::INT;
        next();
        return true;
    } else if (typeName == "STRING") {
        out = ColumnType::STRING;
        next();
        return true;
    }
    errorMsg = "未知的列类型: " + current_.text + "，目前只支持 INT / STRING";
    return false;
}

// 解析字面量（整数或字符串）
// 返回字符串形式，交给 Table 做类型校验
bool SqlParser::parseLiteral(std::string& out, std::string& errorMsg) {
    if (current_.type == TokenType::INT_LITERAL ||
        current_.type == TokenType::STRING_LITERAL) {
        out = current_.text;
        next();
        return true;
    }
    // 额外允许把 IDENT 当作字符串（例如 INSERT INTO user VALUES (1, Tom, 18)）
    if (current_.type == TokenType::IDENT) {
        out = current_.text;
        next();
        return true;
    }

    errorMsg = "期待一个字面量（整数或字符串），实际是: " + current_.text;
    return false;
}

// --------------------------------------------------------------
// 解析：CREATE TABLE user (id INT, name STRING, age INT);
// 简化语法：
//   CREATE TABLE <ident> ( <ident> <type> [, <ident> <type> ]* )
// --------------------------------------------------------------
std::unique_ptr<SqlStatement> SqlParser::parseCreateTable(std::string& errorMsg) {
    // 已经读到 "CREATE"
    next(); // 吃掉 CREATE

    // 期望 "TABLE"
    if (toUpper(current_.text) != "TABLE") {
        return error("CREATE 之后必须是 TABLE", errorMsg);
    }
    next(); // 吃掉 TABLE

    // 表名
    std::string tableName;
    if (!parseIdentifier(tableName, errorMsg)) {
        return nullptr;
    }

    // 左括号 (
    if (!match(TokenType::LPAREN)) {
        return error("CREATE TABLE 语法错误：缺少 '('", errorMsg);
    }

    std::vector<ColumnDef> columns;

    // 至少一个列定义：name type
    while (true) {
        std::string colName;
        ColumnType colType;

        if (!parseIdentifier(colName, errorMsg)) {
            return nullptr;
        }
        if (!parseColumnType(colType, errorMsg)) {
            return nullptr;
        }

        columns.push_back(ColumnDef{colName, colType});

        // 逗号继续，右括号结束
        if (match(TokenType::COMMA)) {
            continue;
        } else if (match(TokenType::RPAREN)) {
            break;
        } else {
            return error("CREATE TABLE 语法错误：列定义后面只能是 ',' 或 ')'", errorMsg);
        }
    }

    // 可选分号 ;
    if (current_.type == TokenType::SEMICOLON) {
        next();
    }

    auto stmt = std::make_unique<CreateTableStmt>();
    stmt->tableName = tableName;
    stmt->columns = std::move(columns);
    return stmt;
}

std::unique_ptr<SqlStatement> SqlParser::parseDelete(std::string& errorMsg) {
    next();
    if (toUpper(current_.text) != "FROM") {
        return error("DELETE 之后必须是 FROM", errorMsg);
    }
    next();
    auto stmt = std::make_unique<DeleteStmt>();
    if (!parseIdentifier(stmt->tableName, errorMsg)) {
        return nullptr;
    }

    // 可选 WHERE
    if (current_.type == TokenType::IDENT && toUpper(current_.text) == "WHERE") {
        next(); // 吃掉 WHERE

        if (!parseIdentifier(stmt->whereColumn, errorMsg)) {
            return nullptr;
        }
        CompareOp op;
        if (!parseCompareOp(current_.type, op)) {
            return error("DELETE 目前 WHERE 只支持 =, !=, <, <=, >, >=", errorMsg);
        }
        next(); // 吃掉运算符
        stmt->whereOp = op;
        if (!parseLiteral(stmt->whereValue, errorMsg)) {
            return nullptr;
        }
        stmt->hasWhere = true;
    }

    if (current_.type == TokenType::SEMICOLON) {
        next();
    }
    return stmt;
}

std::unique_ptr<SqlStatement> SqlParser::parseUpdate(std::string& errorMsg) {
    next();
    auto stmt = std::make_unique<UpdateStmt>();
    if (!parseIdentifier(stmt->tableName, errorMsg)) {
        return nullptr;
    }
    if (toUpper(current_.text) != "SET") {
        return error("UPDATE 之后必须是 SET", errorMsg);
    }
    next();
    while (true) {
        std::string colName;
        std::string value;
        if (!parseIdentifier(colName, errorMsg)) {
            return nullptr;
        }
        // CompareOp op;
        // if (!parseCompareOp(current_.type, op)) {
        //     return error("DELETE 目前 WHERE 只支持 =, !=, <, <=, >, >=", errorMsg);
        // }
        // next(); // 吃掉运算符
        // stmt->whereOp = op;
        if (!match(TokenType::EQUAL)) {
            return error("UPDATE SET 目前只支持 '='", errorMsg);
        }
        if (!parseLiteral(value, errorMsg)) {
            return nullptr;
        }
        stmt->assignments.emplace_back(colName, value);
        if (match(TokenType::COMMA)) {
            continue;
        }
        break;
    }
    // 可选 WHERE
    if (current_.type == TokenType::IDENT && toUpper(current_.text) == "WHERE") {
        next(); // 吃掉 WHERE

        if (!parseIdentifier(stmt->whereColumn, errorMsg)) {
            return nullptr;
        }
        CompareOp op;
        if (!parseCompareOp(current_.type, op)) {
            return error("DELETE 目前 WHERE 只支持 =, !=, <, <=, >, >=", errorMsg);
        }
        next(); // 吃掉运算符
        stmt->whereOp = op;
        if (!parseLiteral(stmt->whereValue, errorMsg)) {
            return nullptr;
        }
        stmt->hasWhere = true;
    }

    if (current_.type == TokenType::SEMICOLON) {
        next();
    }
    return stmt;
}


// --------------------------------------------------------------
// 解析：INSERT INTO user VALUES (1, 'Tom', 18);
// 简化语法：
//   INSERT INTO <ident> VALUES ( lit [, lit]* )
// --------------------------------------------------------------
std::unique_ptr<SqlStatement> SqlParser::parseInsert(std::string& errorMsg) {
    // 已经读到 "INSERT"
    next(); // 吃掉 INSERT

    if (toUpper(current_.text) != "INTO") {
        return error("INSERT 之后必须是 INTO", errorMsg);
    }
    next(); // 吃掉 INTO

    std::string tableName;
    if (!parseIdentifier(tableName, errorMsg)) {
        return nullptr;
    }

    if (toUpper(current_.text) != "VALUES") {
        return error("INSERT INTO 之后必须是 VALUES", errorMsg);
    }
    next(); // 吃掉 VALUES

    if (!match(TokenType::LPAREN)) {
        return error("INSERT 语法错误：缺少 '('", errorMsg);
    }

    std::vector<std::string> values;
    while (true) {
        std::string v;
        if (!parseLiteral(v, errorMsg)) {
            return nullptr;
        }
        values.push_back(v);

        if (match(TokenType::COMMA)) {
            continue;
        } else if (match(TokenType::RPAREN)) {
            break;
        } else {
            return error("INSERT 语法错误：VALUES 列表后只能是 ',' 或 ')'", errorMsg);
        }
    }

    if (current_.type == TokenType::SEMICOLON) {
        next();
    }

    auto stmt = std::make_unique<InsertStmt>();
    stmt->tableName = tableName;
    stmt->values = std::move(values);
    return stmt;
}

// --------------------------------------------------------------
// 解析：SELECT * FROM user [WHERE col = lit];
// 简化语法：
//   SELECT * FROM <ident> [WHERE <ident> = lit]
// --------------------------------------------------------------
std::unique_ptr<SqlStatement> SqlParser::parseSelect(std::string& errorMsg) {
    next();
    auto stmt = std::make_unique<SelectStmt>();
    stmt -> selectAll = false;
    if (match(TokenType :: STAR)) {
        // select *
        stmt -> selectAll = true;
    } else {
        std::string col;
        if (!parseIdentifier(col, errorMsg)) {
            return nullptr;
        }
        stmt -> selectColumns.push_back(col);
        while (match(TokenType :: COMMA)) {
            if (!parseIdentifier(col, errorMsg)) {
                return nullptr;
            }
            stmt->selectColumns.push_back(col);
        }
    }

    // FROM
    if (toUpper(current_.text) != "FROM") {
        return error("SELECT 后必须跟 FROM", errorMsg);
    }

    next(); // 吃掉 FROM

    if (!parseIdentifier(stmt->tableName, errorMsg)) {
        return nullptr;
    }

    // 是否有 WHERE 子句
    if (current_.type == TokenType::IDENT && toUpper(current_.text) == "WHERE") {
        next(); // 吃掉 WHERE

        // 列名
        if (!parseIdentifier(stmt->whereColumn, errorMsg)) {
            return nullptr;
        }
        CompareOp op;
        if (!parseCompareOp(current_.type, op)) {
            return error("WHERE 子句目前只支持 =, !=, <, <=, >, >=", errorMsg);
        }
        next();
        stmt->whereOp = op;

        if (!parseLiteral(stmt->whereValue, errorMsg)) {
            return nullptr;
        }

        stmt->hasWhere = true;
    }
    if (current_.type == TokenType::SEMICOLON) {
        next();
    }
    return stmt;
}

// ==============================
// 三、SQL 执行器实现
// ==============================

bool executeSql(Database& db, SqlStatement& stmt, std::string& errorMsg) {
    // 尝试按不同类型的语句做 dynamic_cast（类似 Java 的 instanceof + 强转）
    if (auto* createStmt = dynamic_cast<CreateTableStmt*>(&stmt)) {
        if (createStmt->columns.empty()) {
            errorMsg = "CREATE TABLE 至少需要一列";
            return false;
        }
        if (!db.createTable(createStmt->tableName, createStmt->columns, errorMsg)) {
            return false;
        }
        std::cout << "OK\n";
        return true;
    }

    if (auto* insertStmt = dynamic_cast<InsertStmt*>(&stmt)) {
        if (insertStmt->values.empty()) {
            errorMsg = "INSERT 必须提供至少一个值";
            return false;
        }
        if (!db.insertIntoTable(insertStmt->tableName, insertStmt->values, errorMsg)) {
            return false;
        }
        std::cout << "OK\n";
        return true;
    }

    if (auto* selectStmt = dynamic_cast<SelectStmt*>(&stmt)) {
        const Table* table = db.getTable(selectStmt->tableName);
        if (!table) {
            errorMsg = "表不存在: " + selectStmt->tableName;
            return false;
        }

        const auto& cols = table->columns();
        const auto& rows = table->rows();

        int whereColIndex = -1;
        if (selectStmt->hasWhere) {
            for (std::size_t i = 0; i < cols.size(); ++i) {
                if (cols[i].name == selectStmt->whereColumn) {
                    whereColIndex = static_cast<int>(i);
                    break;
                }
            }
            if (whereColIndex == -1) {
                errorMsg = "WHERE 子句中的列不存在: " + selectStmt->whereColumn;
                return false;
            }
        }

        std::vector<int> outColIndex;
        if (selectStmt -> selectAll) {
            outColIndex.reserve(cols.size());
            for (std::size_t i = 0; i < cols.size(); ++i) {
                outColIndex.push_back(static_cast<int>(i));
            }
        } else {
            for (const auto& colName : selectStmt->selectColumns) {
                int idx = -1;
                for (std::size_t i = 0; i < cols.size(); ++i) {
                    if (cols[i].name == colName) {
                        idx = static_cast<int>(i);
                        break;
                    }
                }
                if (idx == -1) {
                    errorMsg = "SELECT 的列不存在: " + colName;
                    return false;
                }
                outColIndex.push_back(idx);
            }
        }
        // 打印表头
        std::cout << "Table: " << selectStmt->tableName;
        if (selectStmt->hasWhere) {
            std::cout << "  WHERE " << selectStmt->whereColumn << " ...";
        }
        std::cout << "\n";

        for (int idx : outColIndex) {
            const auto& c = cols[static_cast<std::size_t>(idx)];
            std::cout << c.name << "(" << columnTypeToString(c.type) << ")\t";
        }
        std::cout << "\n";

        for (const auto& row : rows) {
            if (selectStmt -> hasWhere) {
                if (whereColIndex < 0 || static_cast<std::size_t>(whereColIndex) >= row.values.size()) {
                    continue;
                }
                const std::string& actualValue = row.values[static_cast<std::size_t>(whereColIndex)];
                const auto& colType = cols[static_cast<std::size_t>(whereColIndex)].type;
                if (!matchCondition(actualValue,
                                    selectStmt->whereValue,
                                    colType,
                                    selectStmt->whereOp)) {
                    continue;
                                    }
            }
            for (int idx : outColIndex) {
                if (idx < 0 || static_cast<std::size_t>(idx) >= row.values.size()) {
                    std::cout << "(null)\t";
                } else {
                    std::cout << row.values[static_cast<std::size_t>(idx)] << "\t";
                }
            }
            std::cout << "\n";
        }
        return true;
    }
    // DELETE
    if (auto* deleteStmt = dynamic_cast<DeleteStmt*>(&stmt)) {
        Table* table = const_cast<Table*>(db.getTable(deleteStmt->tableName));
        // 简化处理：Database.getTable 返回 const，我们这里用 const_cast 转为可写引用。
        // 更“正统”的做法是给 Database 增加非 const 版本 getTable，这里先不动整体结构。
        if (!table) {
            errorMsg = "表不存在: " + deleteStmt->tableName;
            return false;
        }

        auto& cols = table->columns();
        auto& rows = table->rowsMutable();

        int whereColIndex = -1;
        if (deleteStmt->hasWhere) {
            for (std::size_t i = 0; i < cols.size(); ++i) {
                if (cols[i].name == deleteStmt->whereColumn) {
                    whereColIndex = static_cast<int>(i);
                    break;
                }
            }
            if (whereColIndex == -1) {
                errorMsg = "WHERE 子句中的列不存在: " + deleteStmt->whereColumn;
                return false;
            }
        }

        std::size_t before = rows.size();

        if (!deleteStmt->hasWhere) {
            rows.clear();
        } else {
            rows.erase(std::remove_if(rows.begin(), rows.end(),
                          [&](const Row& row) {
                              if (whereColIndex < 0 ||
                                  static_cast<std::size_t>(whereColIndex) >= row.values.size()) {
                                  return false;
                              }
                              const std::string& actualValue =
                                  row.values[static_cast<std::size_t>(whereColIndex)];
                              const auto& colType =
                                  cols[static_cast<std::size_t>(whereColIndex)].type;
                              return matchCondition(actualValue,
                                                    deleteStmt->whereValue,
                                                    colType,
                                                    deleteStmt->whereOp);
                          }),
           rows.end());
        }

        std::size_t deleted = before - rows.size();
        std::cout << "(deleted " << deleted << " rows)\n";
        return true;
    }

    // UPDATE
    if (auto* updateStmt = dynamic_cast<UpdateStmt*>(&stmt)) {
        Table* table = const_cast<Table*>(db.getTable(updateStmt->tableName));
        if (!table) {
            errorMsg = "表不存在: " + updateStmt->tableName;
            return false;
        }

        auto& cols = table->columns();
        auto& rows = table->rowsMutable();

        // 1. WHERE 列下标
        int whereColIndex = -1;
        if (updateStmt->hasWhere) {
            for (std::size_t i = 0; i < cols.size(); ++i) {
                if (cols[i].name == updateStmt->whereColumn) {
                    whereColIndex = static_cast<int>(i);
                    break;
                }
            }
            if (whereColIndex == -1) {
                errorMsg = "WHERE 子句中的列不存在: " + updateStmt->whereColumn;
                return false;
            }
        }

        // 2. SET 中每个列的下标
        std::vector<int> assignColIndex;
        assignColIndex.reserve(updateStmt->assignments.size());

        for (const auto& pair : updateStmt->assignments) {
            const std::string& colName = pair.first;
            int idx = -1;
            for (std::size_t i = 0; i < cols.size(); ++i) {
                if (cols[i].name == colName) {
                    idx = static_cast<int>(i);
                    break;
                }
            }
            if (idx == -1) {
                errorMsg = "UPDATE 语句中要更新的列不存在: " + colName;
                return false;
            }
            assignColIndex.push_back(idx);
        }

        // 简化：这里没有再做 INT 类型校验（可以作为后续优化点）
        // 3. 逐行更新
        std::size_t updated = 0;
        for (auto& row : rows) {
            if (updateStmt->hasWhere) {
                if (whereColIndex < 0 ||
                    static_cast<std::size_t>(whereColIndex) >= row.values.size()) {
                    continue;
                }
                const std::string& actualValue =
                    row.values[static_cast<std::size_t>(whereColIndex)];
                const auto& colType =
                    cols[static_cast<std::size_t>(whereColIndex)].type;

                if (!matchCondition(actualValue,
                                updateStmt->whereValue,
                                colType,
                                updateStmt->whereOp)) {
                    continue;
                                }
            }

            // 匹配 WHERE 条件的行，执行 SET
            for (std::size_t k = 0; k < assignColIndex.size(); ++k) {
                int idx = assignColIndex[k];
                if (static_cast<std::size_t>(idx) >= row.values.size()) continue;
                const std::string& newVal = updateStmt->assignments[k].second;
                row.values[static_cast<std::size_t>(idx)] = newVal;
            }
            ++updated;
        }

        std::cout << "(updated " << updated << " rows)\n";
        return true;
    }

    errorMsg = "未知的 SQL 语句类型";
    return false;
}



