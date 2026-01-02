cmake_minimum_required(VERSION 3.10)
project(NoSQL_DBMS_Network)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -pthread -Wall -Wextra")

# Общие файлы для всех проектов
set(COMMON_SOURCES
    json_parser.cpp
    network_protocol.cpp
    VectorImpl.cpp      # ДОБАВЬТЕ ЭТОТ ФАЙЛ
    map.cpp            # ДОБАВЬТЕ ЭТОТ ФАЙЛ
)

# === Сервер БД (db_server) ===
set(SERVER_SOURCES
    db_server.cpp
    database.cpp
    collection.cpp
    document.cpp
    QueryCondition.cpp
)

# Реализации шаблонов (заголовочные файлы)
set(TEMPLATE_IMPL_HEADERS
    hash_tt.h          # Реализация HashMapT
    vector_template.h  # Реализация TVector (если есть)
)

# Проверяем существование файлов
set(ALL_SERVER_SOURCES_FOUND TRUE)
foreach(source_file ${SERVER_SOURCES})
    if(NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${source_file})
        message(WARNING "Server source file not found: ${source_file}")
        set(ALL_SERVER_SOURCES_FOUND FALSE)
    endif()
endforeach()

if(ALL_SERVER_SOURCES_FOUND)
    add_executable(db_server
        server_main.cpp
        ${SERVER_SOURCES}
        ${COMMON_SOURCES}
    )
    
    # Добавляем текущую директорию для include
    target_include_directories(db_server PRIVATE .)
    
    # Добавляем заголовочные файлы как зависимости
    target_sources(db_server PRIVATE ${TEMPLATE_IMPL_HEADERS})
    
    target_compile_options(db_server PRIVATE -pthread)
    target_link_libraries(db_server pthread)
    
    message(STATUS "DB server target added")
else()
    message(WARNING "DB server target NOT added - missing source files")
endif()

# === Клиент БД (db_client) ===
set(CLIENT_SOURCES
    db_client.cpp
)

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/client_main.cpp AND 
   EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/db_client.cpp)
    add_executable(db_client
        client_main.cpp
        ${CLIENT_SOURCES}
        ${COMMON_SOURCES}
    )
    
    target_include_directories(db_client PRIVATE .)
    target_sources(db_client PRIVATE ${TEMPLATE_IMPL_HEADERS})
    target_compile_options(db_client PRIVATE -pthread)
    target_link_libraries(db_client pthread)
    
    message(STATUS "DB client target added")
else()
    message(WARNING "DB client target NOT added - missing source files")
endif()

# === SIEM Agent ===
set(SIEM_SOURCES
    agent_main.cpp
    log_collector.cpp
    config_manager.cpp
)

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/agent_main.cpp AND 
   EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/log_collector.cpp)
    add_executable(siem_agent
        ${SIEM_SOURCES}
        ${COMMON_SOURCES}
    )
    
    target_include_directories(siem_agent PRIVATE .)
    target_sources(siem_agent PRIVATE ${TEMPLATE_IMPL_HEADERS})
    target_compile_options(siem_agent PRIVATE -pthread)
    target_link_libraries(siem_agent pthread)
    
    message(STATUS "SIEM agent target added")
else()
    message(WARNING "SIEM agent target NOT added - missing source files")
endif()

# Копирование конфигурационных файлов
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/siem_config.json)
    configure_file(
        ${CMAKE_CURRENT_SOURCE_DIR}/siem_config.json
        ${CMAKE_CURRENT_BINARY_DIR}/siem_config.json
        COPYONLY
    )
    message(STATUS "SIEM config file will be copied")
endif()

message(STATUS "==============================================")
message(STATUS "Available targets:")
if(ALL_SERVER_SOURCES_FOUND)
    message(STATUS "  db_server    - NoSQL database server")
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/client_main.cpp)
    message(STATUS "  db_client    - Database client")
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/agent_main.cpp)
    message(STATUS "  siem_agent   - SIEM security agent")
endif()
message(STATUS "==============================================")