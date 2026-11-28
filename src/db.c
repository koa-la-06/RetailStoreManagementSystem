#include "db.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>

static void trim(char *text)
{
    char *start = text;
    char *end;
    while (*start == ' ' || *start == '\t' || *start == '\r' || *start == '\n') start++;
    if (start != text) memmove(text, start, strlen(start) + 1);
    end = text + strlen(text);
    while (end > text && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' || end[-1] == '\n')) end--;
    *end = '\0';
}

int db_load_config(DbConfig *config)
{
    const char *path;
    FILE *file;
    char line[1024];

    if (config == NULL) return -1;
    memset(config, 0, sizeof(*config));
    path = getenv("RETAIL_CONF");
    if (path == NULL || *path == '\0') path = RETAIL_CONF_DEFAULT;

    file = fopen(path, "r");
    if (file == NULL) {
        fprintf(stderr, "Cannot open config: %s\n", path);
        return -1;
    }

    while (fgets(line, sizeof(line), file) != NULL) {
        char *eq = strchr(line, '=');
        char *key;
        char *value;
        if (eq == NULL) continue;
        *eq = '\0';
        key = line;
        value = eq + 1;
        trim(key);
        trim(value);
        if (strcmp(key, "db_host") == 0) snprintf(config->host, sizeof(config->host), "%s", value);
        else if (strcmp(key, "db_user") == 0) snprintf(config->user, sizeof(config->user), "%s", value);
        else if (strcmp(key, "db_pass") == 0) snprintf(config->pass, sizeof(config->pass), "%s", value);
        else if (strcmp(key, "db_name") == 0) snprintf(config->name, sizeof(config->name), "%s", value);
    }

    if (ferror(file)) {
        fclose(file);
        return -1;
    }
    if (fclose(file) != 0) return -1;
    if (config->host[0] == '\0' || config->user[0] == '\0' ||
        config->pass[0] == '\0' || config->name[0] == '\0') {
        fprintf(stderr, "Config requires db_host, db_user, db_pass and db_name\n");
        return -1;
    }
    return 0;
}

MYSQL *db_connect(const DbConfig *config)
{
    MYSQL *mysql;

    if (config == NULL) return NULL;
    mysql = mysql_init(NULL);
    if (mysql == NULL) return NULL;
    if (mysql_real_connect(mysql, config->host, config->user, config->pass,
                           config->name, 0, NULL, 0) == NULL) {
        fprintf(stderr, "MySQL: %s\n", mysql_error(mysql));
        mysql_close(mysql);
        return NULL;
    }
    if (mysql_set_character_set(mysql, "utf8mb4") != 0) {
        fprintf(stderr, "MySQL charset: %s\n", mysql_error(mysql));
        mysql_close(mysql);
        return NULL;
    }
    return mysql;
}

void db_close(MYSQL *mysql)
{
    if (mysql != NULL) mysql_close(mysql);
}

int db_execute(MYSQL *mysql, const char *sql)
{
    if (mysql == NULL || sql == NULL) return -1;
    if (mysql_query(mysql, sql) != 0) {
        fprintf(stderr, "MySQL: %s\n", mysql_error(mysql));
        return -1;
    }
    return 0;
}
