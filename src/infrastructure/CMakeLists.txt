# Infrastructure library
add_library(infrastructure STATIC
    persistence/UserRepositoryInMemory.cpp
    persistence/UserRepositoryInDb.cpp
    persistence/ProductRepositoryInDb.cpp
    persistence/DbAdapter.h
    persistence/IDatabaseConnection.h
    persistence/ISqlHelper.h
    persistence/SqlTraits.h
    persistence/sqlserver/SqlServerHelper.h
    persistence/sqlserver/SqlServerConnection.h
    logging/ConsoleLogger.cpp
)

# PostgreSQL configuration
set(PostgreSQL_INCLUDE_DIR
    "C:/Program Files/PostgreSQL/18/include"
)

set(PostgreSQL_LIBRARY
    "C:/Program Files/PostgreSQL/18/lib/libpq.lib"
)

# Find dependencies
find_package(ODBC REQUIRED)
find_package(PostgreSQL REQUIRED)

message(STATUS "PostgreSQL_FOUND: ${PostgreSQL_FOUND}")
message(STATUS "PostgreSQL_INCLUDE_DIRS: ${PostgreSQL_INCLUDE_DIRS}")
message(STATUS "PostgreSQL_LIBRARIES: ${PostgreSQL_LIBRARIES}")

target_include_directories(infrastructure
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
    PRIVATE
        "${PostgreSQL_INCLUDE_DIRS}"
)

# Link dependencies
target_link_libraries(infrastructure
    PUBLIC
        domain
        PostgreSQL::PostgreSQL
    PRIVATE
        ODBC::ODBC
)

# Include directories
target_include_directories(infrastructure
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)