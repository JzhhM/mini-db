//
// CommandProcessor —— 命令处理器
// Created by jz on 2025/12/4.
//
#pragma once
#ifndef MINI_DB_COMMOD_PROCESSOR_H
#define MINI_DB_COMMOD_PROCESSOR_H
#include <string>
class Database;

class CommandProcessor {
public:
    explicit CommandProcessor(Database& db);

    // 行命令处理
    bool processLine(const std::string& line);

private:
    Database* db_;
};


#endif //MINI_DB_COMMOD_PROCESSOR_H