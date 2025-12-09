cmake_minimum_required(VERSION 4.0)
# 定义一个工程：
#   - 名称：mini_db_cpp
#   - 版本号：0.1.0
project(mini_db VERSION 0.1.0)
# 设置 C++ 标准为 C++26
set(CMAKE_CXX_STANDARD 26)

# 定义一个可执行文件 target，名称叫 mini_db
# 括号里是参与编译的源码文件列表。
add_executable(mini_db src/main.cpp
        src/core/database.cpp
        src/core/database.h
        src/core/commod_processor.cpp
        src/core/commod_processor.h
        src/storage/storage.cpp
        src/storage/storage.h
        src/core/table.cpp
        src/core/table.h
        src/storage/table_storage.cpp
        src/storage/table_storage.h
        src/sql/sql_parser.cpp
        src/sql/sql_parser.h
        src/storage/file_manager.cpp
        src/storage/file_manager.h
        src/storage/page.cpp
        src/storage/page.h)

# 添加头文件搜索路径。
# 让 #include "database.h" 能找到 src/database.h。
target_include_directories(mini_db PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)