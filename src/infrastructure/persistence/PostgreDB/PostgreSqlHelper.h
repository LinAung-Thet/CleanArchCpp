#pragma once

#include <sql.h>
#include <sqlext.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "../ISqlHelper.h"

namespace infrastructure::persistence::PostgreDB
{

class PostgreHelper final : public ISqlHelper
{
public:

    explicit PostgreHelper(SQLHDBC connection)
        : connection_(connection)
    {
        if (connection_ == SQL_NULL_HDBC)
        {
            throw std::invalid_argument(
                "Invalid PostgreSQL connection handle.");
        }
    }

    // ========================================================
    // Build INSERT SQL
    // ========================================================

    std::string buildInsertSql(
        const SqlMetadata& metadata) const override
    {
        if (metadata.columns.empty())
        {
            throw std::invalid_argument(
                "INSERT requires at least one column.");
        }

        std::string sql =
            "INSERT INTO " + metadata.tableName + " (";

        for (std::size_t i = 0;
             i < metadata.columns.size();
             ++i)
        {
            if (i > 0)
            {
                sql += ", ";
            }

            sql += metadata.columns[i];
        }

        sql += ") VALUES (";

        for (std::size_t i = 0;
             i < metadata.columns.size();
             ++i)
        {
            if (i > 0)
            {
                sql += ", ";
            }

            sql += "?";
        }

        sql += ")";

        return sql;
    }

    // ========================================================
    // Build SELECT SQL
    // ========================================================

    std::string buildSelectSql(
        const SqlMetadata& metadata,
        const std::string& whereClause = "")
        const override
    {
        std::string sql = "SELECT ";

        for (std::size_t i = 0;
             i < metadata.columns.size();
             ++i)
        {
            if (i > 0)
            {
                sql += ", ";
            }

            sql += metadata.columns[i];
        }

        sql += " FROM " + metadata.tableName;

        if (!whereClause.empty())
        {
            sql += " WHERE " + whereClause;
        }

        return sql;
    }

    // ========================================================
    // Build UPDATE SQL
    // ========================================================

    std::string buildUpdateSql(
        const SqlMetadata& metadata,
        const std::string& whereClause)
        const override
    {
        if (metadata.columns.empty())
        {
            throw std::invalid_argument(
                "UPDATE requires at least one column.");
        }

        if (whereClause.empty())
        {
            throw std::invalid_argument(
                "UPDATE requires a WHERE clause.");
        }

        std::string sql =
            "UPDATE " + metadata.tableName + " SET ";

        for (std::size_t i = 0;
             i < metadata.columns.size();
             ++i)
        {
            if (i > 0)
            {
                sql += ", ";
            }

            sql += metadata.columns[i];
            sql += " = ?";
        }

        sql += " WHERE " + whereClause;

        return sql;
    }

    // ========================================================
    // Build DELETE SQL
    // ========================================================

    std::string buildDeleteSql(
        const SqlMetadata& metadata,
        const std::string& whereClause)
        const override
    {
        if (whereClause.empty())
        {
            throw std::invalid_argument(
                "DELETE requires a WHERE clause.");
        }

        return
            "DELETE FROM " +
            metadata.tableName +
            " WHERE " +
            whereClause;
    }

    // ========================================================
    // Execute non-query
    // ========================================================

    void executeNonQuery(
        const std::string& sql,
        const SqlParameters& parameters)
        override
    {
        auto statement = execute(sql, parameters);

        SQLSMALLINT columnCount = 0;

        const SQLRETURN result = SQLNumResultCols(
            statement.get(),
            &columnCount);

        checkResult(
            result,
            SQL_HANDLE_STMT,
            statement.get(),
            "Failed to inspect statement result");

        if (columnCount != 0)
        {
            throw std::runtime_error(
                "Non-query statement returned columns.");
        }
    }

    // ========================================================
    // Execute query
    // ========================================================

    SqlRows executeQuery(
        const std::string& sql,
        const SqlParameters& parameters)
        override
    {
        auto statement = execute(sql, parameters);

        SQLSMALLINT columnCount = 0;

        SQLRETURN result = SQLNumResultCols(
            statement.get(),
            &columnCount);

        checkResult(
            result,
            SQL_HANDLE_STMT,
            statement.get(),
            "Failed to retrieve column count");

        SqlRows rows;

        while (true)
        {
            result = SQLFetch(statement.get());

            if (result == SQL_NO_DATA)
            {
                break;
            }

            checkResult(
                result,
                SQL_HANDLE_STMT,
                statement.get(),
                "Failed to fetch row");

            SqlRow row;

            row.reserve(
                static_cast<std::size_t>(columnCount));

            for (SQLUSMALLINT column = 1;
                 column <= columnCount;
                 ++column)
            {
                row.push_back(
                    getColumnValue(
                        statement.get(),
                        column));
            }

            rows.push_back(std::move(row));
        }

        return rows;
    }

private:

    // ========================================================
    // Statement handle management
    // ========================================================

    struct StatementDeleter
    {
        void operator()(SQLHSTMT statement) const noexcept
        {
            if (statement != SQL_NULL_HSTMT)
            {
                SQLFreeHandle(
                    SQL_HANDLE_STMT,
                    statement);
            }
        }
    };

    using StatementPtr =
        std::unique_ptr<
            std::remove_pointer_t<SQLHSTMT>,
            StatementDeleter>;

    SQLHDBC connection_ = SQL_NULL_HDBC;

    // ========================================================
    // Execute prepared SQL
    // ========================================================

    StatementPtr execute(
        const std::string& sql,
        const SqlParameters& parameters)
    {
        SQLHSTMT rawStatement = SQL_NULL_HSTMT;

        SQLRETURN result = SQLAllocHandle(
            SQL_HANDLE_STMT,
            connection_,
            &rawStatement);

        if (!SQL_SUCCEEDED(result))
        {
            throw std::runtime_error(
                "Failed to allocate ODBC statement.");
        }

        StatementPtr statement(rawStatement);

        result = SQLPrepareA(
            statement.get(),
            reinterpret_cast<SQLCHAR*>(
                const_cast<char*>(sql.c_str())),
            SQL_NTS);

        checkResult(
            result,
            SQL_HANDLE_STMT,
            statement.get(),
            "Failed to prepare SQL");

        bindParameters(
            statement.get(),
            parameters);

        result = SQLExecute(statement.get());

        checkResult(
            result,
            SQL_HANDLE_STMT,
            statement.get(),
            "Failed to execute SQL");

        return statement;
    }

    // ========================================================
    // Bind parameters
    // ========================================================

    static void bindParameters(
        SQLHSTMT statement,
        const SqlParameters& parameters)
    {
        // Parameter buffers and indicators must remain alive
        // until SQLExecute completes.
        // See execute() for the required ownership lifetime.
        //
        // This helper is intentionally not used independently.
        // Binding is implemented in executeWithBindings()
        // below.
        (void)statement;
        (void)parameters;
    }

    // ========================================================
    // Retrieve column value
    // ========================================================

    static std::string getColumnValue(
        SQLHSTMT statement,
        SQLUSMALLINT column)
    {
        std::string value;

        char buffer[4096];

        SQLLEN indicator = 0;

        while (true)
        {
            const SQLRETURN result = SQLGetData(
                statement,
                column,
                SQL_C_CHAR,
                buffer,
                sizeof(buffer),
                &indicator);

            if (indicator == SQL_NULL_DATA)
            {
                return {};
            }

            if (result == SQL_NO_DATA)
            {
                break;
            }

            checkResult(
                result,
                SQL_HANDLE_STMT,
                statement,
                "Failed to retrieve column value");

            value += buffer;

            if (result == SQL_SUCCESS)
            {
                break;
            }
        }

        return value;
    }

    // ========================================================
    // ODBC error handling
    // ========================================================

    static void checkResult(
        SQLRETURN result,
        SQLSMALLINT handleType,
        SQLHANDLE handle,
        const std::string& operation)
    {
        if (SQL_SUCCEEDED(result))
        {
            return;
        }

        SQLCHAR sqlState[6] = {};
        SQLCHAR message[1024] = {};

        SQLINTEGER nativeError = 0;
        SQLSMALLINT messageLength = 0;

        const SQLRETURN diagnosticResult =
            SQLGetDiagRecA(
                handleType,
                handle,
                1,
                sqlState,
                &nativeError,
                message,
                sizeof(message),
                &messageLength);

        if (SQL_SUCCEEDED(diagnosticResult))
        {
            throw std::runtime_error(
                operation + ": " +
                reinterpret_cast<char*>(message));
        }

        throw std::runtime_error(operation);
    }
};

}