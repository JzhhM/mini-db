//
// Created by jz on 2025/12/8.
//

#include "file_manager.h"
#include <iostream>

FileManager::FileManager(const std::string &filename)
    : filename_(filename){
    // 这里使用 binary 模式，避免文本模式的换行转换
    file_.open(filename_, std::ios::in | std::ios::out | std::ios::binary);
    if (!file_.is_open()) {
        file_.clear();
        file_.open(filename_, std::ios::out | std::ios::binary);
        file_.close();
        file_.open(filename_, std::ios::in | std::ios::out | std::ios::binary);
        if (!file_.is_open()) {
            std::cerr << "[FileManager] 无法打开文件: " << filename_ << "\n";
        }
    }
}

FileManager::~FileManager() {
    if (file_.is_open()) {
        file_.close();
    }
}

bool FileManager::isOpen() const {
    return file_.is_open();
}

bool FileManager::seekToPage(std::size_t pageId) const {
    if (!file_.is_open()) {
        return false;
    }
    std::size_t offset = pageId * PAGE_SIZE;
    file_.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
    file_.seekp(static_cast<std::streamoff>(offset), std::ios::beg);
    return !file_.fail();
}

bool FileManager::readPage(std::size_t pageId, Page& outPage) {
    if (!seekToPage(pageId)) {
        return false;
    }
    file_.read(outPage.rawData(), static_cast<std::streamsize>(PAGE_SIZE));
    if (file_.gcount() < static_cast<std::streamsize>(PAGE_SIZE)) {
        // 如果文件比想读的页小，说明这是空页，可以补0
        auto readBytes = static_cast<std::size_t>(file_.gcount());
        if (readBytes < PAGE_SIZE) {
            std::memset(outPage.rawData() + readBytes, 0, PAGE_SIZE - readBytes);
        }
    }
    return true;
}

bool FileManager::writePage(std::size_t pageId, const Page& page) {
    if (!seekToPage(pageId)) {
        return false;
    }
    file_.write(page.rawData(), static_cast<std::streamsize>(PAGE_SIZE));
    file_.flush();
    return !file_.fail();
}

std::size_t FileManager::appendPage(const Page& page) {
    if (!file_.is_open()) {
        return 0;
    }

    // 移动到文件末尾
    file_.seekp(0, std::ios::end);
    std::size_t fileSize = static_cast<std::streamoff>(file_.tellp());

    std::size_t newPageId = fileSize / PAGE_SIZE;
    file_.write(page.rawData(), static_cast<std::streamsize>(PAGE_SIZE));
    file_.flush();

    return newPageId;
}

std::size_t FileManager::pageCount() const {
    if (!file_.is_open()) {
        return 0;
    }
    // 保存当前位置
    auto cur = file_.tellg();
    file_.seekg(0, std::ios::end);
    std::size_t fileSize = static_cast<std::size_t>(file_.tellg());
    file_.seekg(cur, std::ios::beg);

    return fileSize / PAGE_SIZE;
}


