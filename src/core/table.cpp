//
// Created by jz on 2025/12/4.
//

#include "table.h"
#include "iostream"
#include "cctype"
#include "filesystem"
#include "storage/file_manager.h"
#include "storage/table_storage.h"

std::string columnTypeToString(ColumnType type) {
    switch (type) {
        case ColumnType::INT:
            return "INT";
        case ColumnType::STRING:
            return "STRING";
        default:
            return "UNKNOWN";
    }
}
Table::Table(const std::string &name, const std::vector<ColumnDef> &columns)
    : name_(name),
      columns_(columns),
      rows_() {
    initStorageFile();
}

void Table::initStorageFile() {
    if (name_.empty()) {
        return;
    }

    try {
        std::filesystem::create_directories("data");
    } catch (...) {

    }

    dataFilename_ = "data/" + name_ + ".tbl";
    fileManager_ = std::make_unique<FileManager>(dataFilename_);
    if (!fileManager_ || !fileManager_->isOpen()) {
        std::cerr << "[Table] 打开数据文件失败: " << dataFilename_ << std::endl;
        pageCount_ = 0;
        return;
    }
    // 4) 读取当前一共有多少页
    pageCount_ = fileManager_->pageCount();

    if (pageCount_ > 0) {
        loadRowsFromDisk();
    }
}

void Table::loadRowsFromDisk() {
    if (!fileManager_ || !fileManager_->isOpen()) {
        return;
    }
    // 避免重复加载
    rows_.clear();
    for (std::size_t pageId = 0; pageId < pageCount_; ++pageId) {
        Page page;
        if (!fileManager_->readPage(pageId, page)) {
            std::cerr << "[Table] 读取数据页失败, pageId=" << pageId << std::endl;
            continue;
        }
        // 页头 4 字节存的是“已经使用的字节数”
        int used = page.readInt(0);
        if (used <= 4) {
            // 说明这一页还没有数据行
            continue;
        }

        std::size_t offset = 4;
        while (offset < static_cast<std::size_t>(used)) {
            Row row;
            std::size_t newOffset = TableStorage::readRowFromPage(page, offset,row, columns_);
            if (newOffset <= offset) {
                break;
            }
            offset = newOffset;
            if (row.values.size() != columns_.size()) {
                std::cerr << "[Table] 警告: 从磁盘读出的行列数("
                          << row.values.size() << ") 与表定义列数("
                          << columns_.size() << ") 不一致\n";
            }
            rows_.push_back(std::move(row));
        }
    }
}


static bool isInteger(const std::string &s) {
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

bool Table::insertRow(const std::vector<std::string> &values, std::string &errorMsg) {
    if (values.size() != columns_.size()) {
        errorMsg = "列数量不匹配：期待 " + std::to_string(columns_.size())
                 + " 列，实际传入 " + std::to_string(values.size()) + " 列";
        return false;
    }

    for (std::size_t i = 0; i < columns_.size(); ++i) {
        const ColumnDef &column = columns_[i];
        const std::string& v = values[i];
        if (column.type == ColumnType::INT) {
            if (!isInteger(v)) {
                errorMsg = "插入失败：列 '" + column.name
                         + "' 类型为 INT，但值 '" + v + "' 不是合法整数";
                return false;
            }
        }
    }

    Row row;
    row.values = values;
    rows_.push_back(row);

    // 写入磁盘
    if (!fileManager_ || !fileManager_->isOpen()) {
        initStorageFile();
        if (!fileManager_ || !fileManager_->isOpen()) {
            // 这里不算致命错误：只要内存成功写入，我们就返回 true，
            // 只是打印个警告：当前插入的数据不会持久化到 .tbl 文件。
            std::cerr << "[Table] 警告：数据只写入内存，未写入磁盘\n";
            return true;
        }
    }
    Page page;
    std::size_t targetPageId;
    if (pageCount_ == 0) {
        // 没有任何数据也，新建
        Page newPage;
        // 约定：page 开头 4 字节存“已使用偏移量”，初始化为 4（跳过自己）
        newPage.writeInt(0, 4);
        targetPageId = fileManager_-> appendPage(newPage);
        pageCount_ = 1;
        page = newPage;
    } else {
        // 读出最后一页，尝试往最后一页追加这一行
        targetPageId = pageCount_ -1;
        if (!fileManager_->readPage(targetPageId, page)) {
            errorMsg = "读取数据页失败";
            return false;
        }
    }

    // 当前页已经使用的偏移量
    int used = page.readInt(0);
    if (used <= 0) {
        used = 4;
    }

    // 计算当前这一行序列化后需要多少字节
    std::size_t rowSize = TableStorage::calcRowSize(row, columns_);

    // 当前页空间不足
    if (static_cast<std::size_t>(used) + rowSize > PAGE_SIZE) {
        Page newPage;
        newPage.writeInt(0, 4);
        targetPageId = fileManager_-> appendPage(newPage);
        pageCount_ ++;
        page = newPage;
        used = 4;
    }

    // 把行写入 page，从 used 这个偏移量开始
    std::size_t newOffset = TableStorage::writeRowToPage(page, static_cast<std::size_t>(used), row, columns_);

    page.writeInt(0, static_cast<std::int32_t>(newOffset));
    // 把页刷回文件
    if (!fileManager_->writePage(targetPageId, page)) {
        errorMsg = "写入数据页失败";
        return false;
    }
    return true;
}

const std::string& Table::name() const {
    return name_;
}

// Getter: 列定义列表
const std::vector<ColumnDef>& Table::columns() const {
    return columns_;
}

// Getter: 行列表
const std::vector<Row>& Table::rows() const {
    return rows_;
}

std::vector<Row>& Table::rowsMutable() {
    return rows_;
}


