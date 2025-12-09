//
// Created by jz on 2025/12/8.
//

#ifndef MINI_DB_FILE_MANAGER_H
#define MINI_DB_FILE_MANAGER_H
#include <string>
#include <fstream>
#include "storage/page.h"


// ===============================
// FileManager：文件页管理器
// - 负责按“页”为单位读写文件
// - pageId 从 0 开始，每一页大小固定 PAGE_SIZE
// ===============================
class FileManager {
public:
    explicit FileManager(const std::string& filename);
    ~FileManager();
    bool isOpen() const;

    bool readPage(std::size_t pageId, Page& outPage);

    //写入指定页（覆盖）
    bool writePage(std::size_t pageId, const Page& page);

    // 在文件末尾追加一页，返回新页的 pageId
    std::size_t appendPage(const Page& page);

    // 获取当前文件中总页数
    std::size_t pageCount() const;

private:
    std::string filename_;
    mutable std::fstream file_; //可读写文件流
    bool seekToPage(std::size_t pageId) const;
};


#endif //MINI_DB_FILE_MANAGER_H