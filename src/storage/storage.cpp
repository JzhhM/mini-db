//
// Created by jz on 2025/12/4.
//

#include "storage.h"
#include <fstream>
#include <iostream>

PlainTextStorageEngine::PlainTextStorageEngine(const std::string &filename)
    : filename_(filename){
}

void PlainTextStorageEngine::load(KvStore& store) {
    std::ifstream in(filename_);
    if (!in.is_open()) {
        std::cerr << "[INFO] 数据文件不存在，将创建新库: " << filename_ << std::endl;
        return;
    }
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;

        std::size_t pos = line.find('\t');
        if (pos == std::string::npos) {
            continue; // 格式不正确就忽略
        }

        std::string key = line.substr(0, pos);
        std::string value = line.substr(pos + 1);
        store[key] = value;
    }
    std::cerr << "[INFO] 已从文件加载数据: " << filename_ << std::endl;
}
void PlainTextStorageEngine::save(const KvStore& store) {
    std::ofstream out(filename_, std::ios::trunc);
    if (!out.is_open()) {
        std::cerr << "[ERROR] 无法写入数据文件: " << filename_ << std::endl;
        return;
    }

    for (const auto& pair : store) {
        out << pair.first << '\t' << pair.second << '\n';
    }

    std::cerr << "[INFO] 数据已保存到文件: " << filename_ << std::endl;
}
