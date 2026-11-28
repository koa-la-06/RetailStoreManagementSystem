#include "db.h"
#include "util.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    DbConfig config;
    MYSQL *mysql;
    MYSQL_STMT *stmt;
    MYSQL_BIND bind[5];
    char salt[33];
    char hash[65];

    if (argc != 4) {
        fprintf(stderr, "Usage: %s \"Name\" email password\n", argv[0]);
        return 2;
    }
    if (strlen(argv[1]) == 0 || strlen(argv[2]) == 0 || strlen(argv[3]) == 0) {
        fprintf(stderr, "Name, email and password are required\n");
        return 2;
    }
    if (db_load_config(&config) != 0) return 1;
    mysql = db_connect(&config);
    if (mysql == NULL) return 1;
    if (random_hex(salt, sizeof(salt), 16) != 0 ||
        hash_password(argv[3], salt, hash, sizeof(hash)) != 0) {
        db_close(mysql);
        fprintf(stderr, "Password setup failed\n");
        return 1;
    }

    stmt = mysql_stmt_init(mysql);
    if (stmt == NULL) {
        db_close(mysql);
        fprintf(stderr, "Statement allocation failed\n");
        return 1;
    }
    {
        static const char sql[] = "INSERT INTO users (name,email,password_hash,salt,role) VALUES (?,?,?,?,'admin')";
        if (mysql_stmt_prepare(stmt, sql, strlen(sql)) != 0) {
            fprintf(stderr, "MySQL: %s\n", mysql_stmt_error(stmt));
            mysql_stmt_close(stmt);
            db_close(mysql);
            return 1;
        }
    }
    memset(bind, 0, sizeof(bind));
    bind[0].buffer_type = MYSQL_TYPE_STRING;
    bind[0].buffer = argv[1];
    bind[0].buffer_length = strlen(argv[1]);
    bind[1].buffer_type = MYSQL_TYPE_STRING;
    bind[1].buffer = argv[2];
    bind[1].buffer_length = strlen(argv[2]);
    bind[2].buffer_type = MYSQL_TYPE_STRING;
    bind[2].buffer = hash;
    bind[2].buffer_length = 64;
    bind[3].buffer_type = MYSQL_TYPE_STRING;
    bind[3].buffer = salt;
    bind[3].buffer_length = 32;
    if (mysql_stmt_bind_param(stmt, bind) != 0 || mysql_stmt_execute(stmt) != 0) {
        fprintf(stderr, "MySQL: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        db_close(mysql);
        return 1;
    }
    mysql_stmt_close(stmt);
    db_close(mysql);
    printf("Admin created successfully: %s\n", argv[2]);
    return 0;
}
