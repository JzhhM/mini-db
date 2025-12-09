//
// Created by jz on 2025/12/5.
//
#pragma once
#include <string>
#include <vector>
#include <memory>
#include <core/table.h>


#ifndef MINI_DB_SQL_PARSER_H
#define MINI_DB_SQL_PARSER_H

class Database;

enum class TokenType {
    IDENT,          // 标识符（表名、列名、关键字等），例如 user / id / SELECT
    INT_LITERAL,    // 整数字面量，例如 123
    STRING_LITERAL, // 字符串字面量，例如 'Tom'
    STAR,           // *
    COMMA,          // ,
    LPAREN,         // (
    RPAREN,         // )
    EQUAL,        // =
    LT,           // <
    GT,           // >
    LE,           // <=
    GE,           // >=
    NOT_EQUAL,    // != 或 <>
    SEMICOLON,      // ;
    END_OF_INPUT    // 输入结束（虚拟 token）
};

enum class CompareOp {
    EQ,  // =
    NE,  // != 或 <>
    LT,  // <
    LE,  // <=
    GT,  // >
    GE   // >=
};

struct Token {
    TokenType type;
    std::string text; // 原始文本
};

struct SqlStatement {
    virtual ~SqlStatement() = default;
};

struct CreateTableStmt: public SqlStatement {
    std::string tableName;
    std::vector<ColumnDef> columns;
};

struct InsertStmt : public SqlStatement {
    std::string tableName;
    std::vector<std::string> values;
};

struct SelectStmt : public SqlStatement {
    std::string tableName;

    // 列清单
    bool selectAll = true;
    std::vector<std::string> selectColumns;

    // 条件
    bool hasWhere = false;
    std::string whereColumn;
    std::string whereValue;

    CompareOp whereOp = CompareOp::EQ;
};

struct DeleteStmt : public SqlStatement {
    std::string tableName;
    bool hasWhere = false;
    std::string whereColumn;
    std::string whereValue;
    CompareOp whereOp = CompareOp::EQ;
};

struct UpdateStmt : public SqlStatement {
    std::string tableName;

    // set 列表
    std::vector<std::pair<std::string, std::string>> assignments;
    bool hasWhere = false;
    std::string whereColumn;
    std::string whereValue;
    CompareOp whereOp = CompareOp::EQ;
};

class SqlLexer {
    public:
        explicit SqlLexer(const std::string& sql);

        explicit SqlLexer(int _cpp_par_);

        Token nextToken();

    private:
        const std::string sql_;
        std::size_t pos_;
        void skipWhitespace();
        char peekChar() const;
        char getChar();
};
class SqlParser {
    public:
        explicit SqlParser(const std::string& sql);
        std::unique_ptr<SqlStatement> parse(std::string& errorMsg);
    private:
        SqlLexer lexer_;
        Token current_;
        Token next();
        bool match(TokenType type);
        std::unique_ptr<SqlStatement> parseStatement(std::string& errorMsg);
        std::unique_ptr<SqlStatement> parseCreateTable(std::string& errorMsg);
        std::unique_ptr<SqlStatement> parseInsert(std::string& errorMsg);
        std::unique_ptr<SqlStatement> parseSelect(std::string& errorMsg);
        std::unique_ptr<SqlStatement> parseDelete(std::string& errorMsg);
        std::unique_ptr<SqlStatement> parseUpdate(std::string& errorMsg);

        // 辅助解析：标识符、类型、字面量
        bool parseIdentifier(std::string& out, std::string& errorMsg);
        bool parseColumnType(ColumnType& out, std::string& errorMsg);
        bool parseLiteral(std::string& out, std::string& errorMsg);
        // 错误构造工具：方便统一写法
        std::unique_ptr<SqlStatement> error(const std::string& msg, std::string& errorMsg);
};
bool executeSql(Database& db, SqlStatement& stmt, std::string& errorMsg);
#endif //MINI_DB_SQL_PARSER_H