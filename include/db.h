#ifndef RETAIL_DB_H
#define RETAIL_DB_H

#include <mariadb/mysql.h>
#include <stddef.h>

#define RETAIL_CONF_DEFAULT "/etc/retail/retail.conf"

typedef struct {
    char host[128];
    char user[128];
    char pass[256];
    char name[128];
} DbConfig;

int db_load_config(DbConfig *config);
MYSQL *db_connect(const DbConfig *config);
void db_close(MYSQL *mysql);
int db_execute(MYSQL *mysql, const char *sql);

#endif
