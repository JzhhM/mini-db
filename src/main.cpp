#include <iostream>
#include <string>
#include "core/database.h"
#include "core/commod_processor.h"

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "用法: " << argv[0] << " <data_file>\n";
        return 1;  // 非 0 表示异常退出
    }
    const std::string dataFile = argv[1];
    Database db(dataFile);
    CommandProcessor processor(db);
    std::cout << "MiniDB 已启动，数据文件: " << dataFile << "\n";
    std::cout << "输入命令，或输入 HELP 查看帮助。\n";
    std::string line;
    while (true) {
        std::cout << "mini-db> ";
        if (!std::getline(std::cin, line)) {
            // 读取失败（例如 Ctrl+D），退出循环
            break;
        }
        // 调用命令处理器执行
        bool keepRunning = processor.processLine(line);
        if (!keepRunning) {
            // 收到 EXIT / QUIT，退出循环
            break;
        }
    }
    return 0;
}