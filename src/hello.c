#include "db.h"
#include "util.h"

#include <stdio.h>

int main(void)
{
    DbConfig config;
    MYSQL *mysql;
    MYSQL_RES *result;
    MYSQL_ROW row;

    if (db_load_config(&config) != 0) {
        http_header("500 Internal Server Error", "text/html; charset=utf-8", NULL);
        puts("<p>Database configuration error.</p>");
        return 1;
    }
    mysql = db_connect(&config);
    if (mysql == NULL) {
        http_header("500 Internal Server Error", "text/html; charset=utf-8", NULL);
        puts("<p>Database connection error.</p>");
        return 1;
    }
    if (mysql_query(mysql, "SELECT COUNT(*) FROM products") != 0) {
        db_close(mysql);
        http_header("500 Internal Server Error", "text/html; charset=utf-8", NULL);
        puts("<p>Database query error.</p>");
        return 1;
    }
    result = mysql_store_result(mysql);
    if (result == NULL) {
        db_close(mysql);
        http_header("500 Internal Server Error", "text/html; charset=utf-8", NULL);
        puts("<p>Database result error.</p>");
        return 1;
    }
    row = mysql_fetch_row(result);
    http_header("200 OK", "text/html; charset=utf-8", NULL);
    printf("<!doctype html><html><body><h1>Retail Store Hello</h1><p>Product count: %s</p></body></html>",
           row != NULL && row[0] != NULL ? row[0] : "0");
    mysql_free_result(result);
    db_close(mysql);
    return 0;
}
