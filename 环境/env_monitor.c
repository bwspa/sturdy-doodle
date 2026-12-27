/*
 * 环境监测数据记录与统计分析系统 —— 控制台版 (C99)
 * 对应 1.c 中的 Web 版源码（8 个模块），使用本地文本文件存储数据。
 *
 * 编译：gcc env_monitor.c -o env_monitor.exe
 * 数据文件：env_stations.txt / env_records.txt / env_config.txt（自动生成）
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
#endif

#define MAX_STATIONS 50
#define MAX_RECORDS  2000
#define MAX_ITEMS    12
#define NAME_LEN     64
#define LOC_LEN      96
#define UNIT_LEN     24
#define TIME_LEN     32
#define LINE_LEN     512

#define FILE_STATIONS "env_stations.txt"
#define FILE_RECORDS  "env_records.txt"
#define FILE_CONFIG   "env_config.txt"
#define FILE_REPORT   "env_report.txt"

/* ---------------- 数据结构 ---------------- */

typedef struct {
    int  id;
    char name[NAME_LEN];
    char location[LOC_LEN];
    char type[NAME_LEN];
} Station;

typedef struct {
    int    id;
    int    station_id;
    char   item[NAME_LEN];
    double value;
    char   unit[UNIT_LEN];
    char   datetime[TIME_LEN];
    int    alert;    /* 1=超标 */
    int    handled;  /* 1=已处理 */
} Record;

typedef struct {
    char   item[NAME_LEN];
    double limit;    /* 上限阈值，-1 表示无上限 */
    char   unit[UNIT_LEN];
    double low;      /* 下限阈值，0 表示无下限 */
} Threshold;

typedef struct {
    Station   stations[MAX_STATIONS];
    int       station_count;
    int       next_station_id;

    Record    records[MAX_RECORDS];
    int       record_count;
    int       next_record_id;

    Threshold limits[MAX_ITEMS];
    int       limit_count;
} AppData;

typedef struct {
    int    count;
    double sum;
    double min;
    double max;
} Stat;

/* ---------------- 基础工具 ---------------- */

static void init_console(void)
{
#ifdef _WIN32
    SetConsoleOutputCP(65001);
    SetConsoleCP(65001);
#endif
}

static void strip_newline(char *s)
{
    s[strcspn(s, "\r\n")] = '\0';
}

/* 去掉分隔符与首尾空白，保证文本文件按 '|' 分隔不会被破坏 */
static void clean_field(char *s)
{
    char *dst = s;
    char *src = s;
    while (*src) {
        if (*src != '|' && *src != '\r' && *src != '\n') {
            *dst++ = *src;
        }
        ++src;
    }
    *dst = '\0';
    while (*s == ' ' || *s == '\t') {
        memmove(s, s + 1, strlen(s));
    }
    {
        size_t n = strlen(s);
        while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t')) {
            s[--n] = '\0';
        }
    }
}

static int read_line(char *buf, size_t size)
{
    if (fgets(buf, (int)size, stdin) == NULL) {
        return 0;
    }
    strip_newline(buf);
    return 1;
}

static int read_text(const char *prompt, char *buf, size_t size, int allow_empty)
{
    char tmp[LINE_LEN];
    for (;;) {
        printf("%s", prompt);
        if (!read_line(tmp, sizeof(tmp))) {
            return 0;
        }
        clean_field(tmp);
        if (tmp[0] != '\0' || allow_empty) {
            strncpy(buf, tmp, size - 1);
            buf[size - 1] = '\0';
            return 1;
        }
        printf("输入不能为空，请重新输入。\n");
    }
}

static int read_int(const char *prompt, int *out)
{
    char buf[LINE_LEN];
    char extra;
    for (;;) {
        printf("%s", prompt);
        if (!read_line(buf, sizeof(buf))) {
            return 0;
        }
        if (sscanf(buf, " %d %c", out, &extra) == 1) {
            return 1;
        }
        printf("输入无效，请输入整数。\n");
    }
}

static int read_double(const char *prompt, double *out)
{
    char buf[LINE_LEN];
    char extra;
    for (;;) {
        printf("%s", prompt);
        if (!read_line(buf, sizeof(buf))) {
            return 0;
        }
        if (sscanf(buf, " %lf %c", out, &extra) == 1) {
            return 1;
        }
        printf("输入无效，请输入数字。\n");
    }
}

static int read_confirm(const char *prompt)
{
    char buf[LINE_LEN];
    printf("%s", prompt);
    if (!read_line(buf, sizeof(buf))) {
        return 0;
    }
    return (buf[0] == 'y' || buf[0] == 'Y');
}

static void pause_enter(void)
{
    char buf[LINE_LEN];
    printf("\n按回车键继续...");
    fflush(stdout);
    (void)read_line(buf, sizeof(buf));
}

static void now_string(char *buf, size_t size)
{
    time_t t = time(NULL);
    struct tm *lt = localtime(&t);
    if (lt) {
        strftime(buf, size, "%Y-%m-%d %H:%M", lt);
    } else {
        strncpy(buf, "1970-01-01 00:00", size - 1);
        buf[size - 1] = '\0';
    }
}

static void stat_init(Stat *s)
{
    s->count = 0;
    s->sum = 0.0;
    s->min = 0.0;
    s->max = 0.0;
}

static void stat_add(Stat *s, double v)
{
    if (s->count == 0) {
        s->min = s->max = v;
    } else {
        if (v < s->min) s->min = v;
        if (v > s->max) s->max = v;
    }
    s->sum += v;
    s->count++;
}

static void print_sep(const char *title)
{
    printf("\n==================== %s ====================\n", title);
}

static void print_sub(const char *title)
{
    printf("\n---------- %s ----------\n", title);
}

/* ---------------- 初始化默认数据 ---------------- */

static const Threshold DEFAULT_LIMITS[] = {
    {"PM2.5", 75.0,  "ug/m3"},
    {"PM10",  150.0, "ug/m3"},
    {"SO2",   150.0, "ug/m3"},
    {"NO2",   200.0, "ug/m3"},
    {"CO",    4.0,   "mg/m3"},
    {"O3",    160.0, "ug/m3"},
    {"噪声",   55.0,  "dB"}
};

static void init_defaults(AppData *d)
{
    int i;
    memset(d, 0, sizeof(*d));
    d->next_station_id = 1;
    d->next_record_id = 1;

    d->limit_count = (int)(sizeof(DEFAULT_LIMITS) / sizeof(DEFAULT_LIMITS[0]));
    for (i = 0; i < d->limit_count; ++i) {
        d->limits[i] = DEFAULT_LIMITS[i];
    }

    /* 示例站点，便于首次体验；可在“系统设置”中清空 */
    strcpy(d->stations[0].name, "城东空气质量站");
    strcpy(d->stations[0].location, "城东区人民路 1 号");
    strcpy(d->stations[0].type, "空气质量");
    d->stations[0].id = d->next_station_id++;
    strcpy(d->stations[1].name, "中心噪声监测点");
    strcpy(d->stations[1].location, "市中心广场");
    strcpy(d->stations[1].type, "噪声");
    d->stations[1].id = d->next_station_id++;
    d->station_count = 2;
}

/* ---------------- 本地文件读写 ---------------- */

static const Threshold *find_limit(const AppData *d, const char *item)
{
    int i;
    for (i = 0; i < d->limit_count; ++i) {
        if (strcmp(d->limits[i].item, item) == 0) {
            return &d->limits[i];
        }
    }
    return NULL;
}

static int compute_alert(const AppData *d, const char *item, double value)
{
    const Threshold *t = find_limit(d, item);
    return t != NULL && ((t->limit >= 0 && value > t->limit) || (t->low > 0 && value < t->low));
}

static void recompute_alerts(AppData *d)
{
    int i;
    for (i = 0; i < d->record_count; ++i) {
        d->records[i].alert = compute_alert(d, d->records[i].item, d->records[i].value);
        if (!d->records[i].alert) {
            d->records[i].handled = 0;
        }
    }
}

static void save_all(const AppData *d)
{
    FILE *fp;
    int i;

    fp = fopen(FILE_STATIONS, "w");
    if (fp) {
        for (i = 0; i < d->station_count; ++i) {
            const Station *s = &d->stations[i];
            fprintf(fp, "%d|%s|%s|%s\n", s->id, s->name, s->location, s->type);
        }
        fclose(fp);
    }

    fp = fopen(FILE_RECORDS, "w");
    if (fp) {
        for (i = 0; i < d->record_count; ++i) {
            const Record *r = &d->records[i];
            fprintf(fp, "%d|%d|%s|%.6g|%s|%s|%d|%d\n",
                    r->id, r->station_id, r->item, r->value,
                    r->unit, r->datetime, r->alert, r->handled);
        }
        fclose(fp);
    }

    fp = fopen(FILE_CONFIG, "w");
    if (fp) {
        for (i = 0; i < d->limit_count; ++i) {
            const Threshold *t = &d->limits[i];
            fprintf(fp, "%s|%.6g|%s|%.6g\n", t->item, t->limit, t->unit, t->low);
        }
        fclose(fp);
    }
}

static void load_all(AppData *d)
{
    FILE *fp;
    char line[LINE_LEN];
    char *p, *a, *b, *c, *e, *f, *g;

    init_defaults(d);

    fp = fopen(FILE_CONFIG, "r");
    if (fp) {
        d->limit_count = 0;
        while (fgets(line, sizeof(line), fp) && d->limit_count < MAX_ITEMS) {
            strip_newline(line);
            p = strtok(line, "|");
            a = strtok(NULL, "|");
            b = strtok(NULL, "|");
            {
                char *lo = strtok(NULL, "|");
                if (p && a && b) {
                    Threshold *t = &d->limits[d->limit_count++];
                    memset(t, 0, sizeof(*t));
                    strncpy(t->item, p, NAME_LEN - 1); t->item[NAME_LEN - 1] = '\0';
                    t->limit = atof(a);
                    strncpy(t->unit, b, UNIT_LEN - 1); t->unit[UNIT_LEN - 1] = '\0';
                    t->low = lo ? atof(lo) : 0;
                }
            }
        }
        fclose(fp);
    }

    fp = fopen(FILE_STATIONS, "r");
    if (fp) {
        d->station_count = 0;
        d->next_station_id = 1;
        while (fgets(line, sizeof(line), fp) && d->station_count < MAX_STATIONS) {
            char *v[9]; int nv = 0;
            strip_newline(line);
            for (p = strtok(line, "|"); p && nv < 9; p = strtok(NULL, "|")) v[nv++] = p;
            if (nv >= 4) {
                Station *s = &d->stations[d->station_count++];
                char *nm, *loc, *ty;
                if (nv >= 9) { nm = v[2]; loc = v[3]; ty = v[4]; }
                else { nm = v[1]; loc = v[2]; ty = v[3]; }
                memset(s, 0, sizeof(*s));
                s->id = atoi(v[0]);
                strncpy(s->name, nm, NAME_LEN - 1);     s->name[NAME_LEN - 1] = '\0';
                strncpy(s->location, loc, LOC_LEN - 1); s->location[LOC_LEN - 1] = '\0';
                strncpy(s->type, ty, NAME_LEN - 1);     s->type[NAME_LEN - 1] = '\0';
                if (s->id >= d->next_station_id) d->next_station_id = s->id + 1;
            }
        }
        fclose(fp);
    }

    fp = fopen(FILE_RECORDS, "r");
    if (fp) {
        d->record_count = 0;
        d->next_record_id = 1;
        while (fgets(line, sizeof(line), fp) && d->record_count < MAX_RECORDS) {
            strip_newline(line);
            p = strtok(line, "|");
            a = strtok(NULL, "|");
            b = strtok(NULL, "|");
            c = strtok(NULL, "|");
            e = strtok(NULL, "|");
            f = strtok(NULL, "|");
            g = strtok(NULL, "|");
            if (p && a && b && c && e && f && g) {
                Record *r = &d->records[d->record_count++];
                r->id = atoi(p);
                r->station_id = atoi(a);
                strncpy(r->item, b, NAME_LEN - 1);     r->item[NAME_LEN - 1] = '\0';
                r->value = atof(c);
                strncpy(r->unit, e, UNIT_LEN - 1);     r->unit[UNIT_LEN - 1] = '\0';
                strncpy(r->datetime, f, TIME_LEN - 1); r->datetime[TIME_LEN - 1] = '\0';
                r->alert = atoi(g);
                {
                    char *h = strtok(NULL, "|");
                    r->handled = h ? atoi(h) : 0;
                }
                if (r->id >= d->next_record_id) d->next_record_id = r->id + 1;
            }
        }
        fclose(fp);
    }
    recompute_alerts(d);
}

static const Station *find_station(const AppData *d, int id)
{
    int i;
    for (i = 0; i < d->station_count; ++i) {
        if (d->stations[i].id == id) {
            return &d->stations[i];
        }
    }
    return NULL;
}

static const char *station_name(const AppData *d, int id)
{
    const Station *s = find_station(d, id);
    return s ? s->name : "(未知站点)";
}

static int count_alerts(const AppData *d, int *handled_out)
{
    int i, n = 0, handled = 0;
    for (i = 0; i < d->record_count; ++i) {
        if (d->records[i].alert) {
            n++;
            if (d->records[i].handled) handled++;
        }
    }
    if (handled_out) *handled_out = handled;
    return n;
}

/* ---------------- 模块 1：总览驾驶舱 ---------------- */

static void m1_overview(const AppData *d)
{
    int alerts, handled, i, start;
    Stat avg;
    print_sep("总览驾驶舱");

    alerts = count_alerts(d, &handled);
    printf("  站点总数：%d    记录总数：%d    超标预警：%d（已处理 %d，待处理 %d）\n",
           d->station_count, d->record_count, alerts, handled, alerts - handled);
    printf("  监测项目阈值：%d 项    存储方式：本地文件\n", d->limit_count);

    print_sub("最近 5 条监测记录");
    if (d->record_count == 0) {
        printf("  （暂无记录，请到“监测数据录入”添加）\n");
    } else {
        start = d->record_count - 5 > 0 ? d->record_count - 5 : 0;
        printf("  %-6s %-16s %-10s %-12s %-10s %s\n",
               "编号", "站点", "项目", "数值", "状态", "时间");
        for (i = start; i < d->record_count; ++i) {
            const Record *r = &d->records[i];
            printf("  %-6d %-16s %-10s %-12.6g %-10s %s\n",
                   r->id, station_name(d, r->station_id), r->item, r->value,
                   r->alert ? "超标!" : "正常", r->datetime);
        }
        stat_init(&avg);
        for (i = 0; i < d->record_count; ++i) stat_add(&avg, d->records[i].value);
        printf("  全部记录均值：%.6g\n", avg.sum / avg.count);
    }
}

/* ---------------- 模块 2：监测站点管理 ---------------- */

static void print_stations(const AppData *d)
{
    int i;
    if (d->station_count == 0) {
        printf("  （暂无站点）\n");
        return;
    }
    printf("  %-6s %-20s %-26s %s\n", "编号", "名称", "位置", "类型");
    for (i = 0; i < d->station_count; ++i) {
        const Station *s = &d->stations[i];
        printf("  %-6d %-20s %-26s %s\n", s->id, s->name, s->location, s->type);
    }
}

static void m2_stations(AppData *d)
{
    int choice, id, i, found;
    Station tmp;

    for (;;) {
        print_sep("监测站点管理");
        printf("  1. 查看站点列表\n  2. 新增站点\n  3. 修改站点\n  4. 删除站点\n  0. 返回上级\n");
        if (!read_int("请选择 [0-4]: ", &choice)) break;
        if (choice == 0) break;

        switch (choice) {
        case 1:
            print_stations(d);
            break;
        case 2:
            if (d->station_count >= MAX_STATIONS) {
                printf("站点数量已达上限 %d。\n", MAX_STATIONS);
                break;
            }
            memset(&tmp, 0, sizeof(tmp));
            if (!read_text("站点名称: ", tmp.name, sizeof(tmp.name), 0)) break;
            if (!read_text("所在位置: ", tmp.location, sizeof(tmp.location), 0)) break;
            if (!read_text("站点类型: ", tmp.type, sizeof(tmp.type), 0)) break;
            tmp.id = d->next_station_id++;
            d->stations[d->station_count++] = tmp;
            save_all(d);
            printf("新增成功，站点编号 %d。\n", tmp.id);
            break;
        case 3:
            print_stations(d);
            if (!read_int("输入要修改的站点编号: ", &id)) break;
            found = -1;
            for (i = 0; i < d->station_count; ++i) {
                if (d->stations[i].id == id) { found = i; break; }
            }
            if (found < 0) { printf("未找到编号 %d 的站点。\n", id); break; }
            if (!read_text("新名称: ", tmp.name, sizeof(tmp.name), 0)) break;
            if (!read_text("新位置: ", tmp.location, sizeof(tmp.location), 0)) break;
            if (!read_text("新类型: ", tmp.type, sizeof(tmp.type), 0)) break;
            strcpy(d->stations[found].name, tmp.name);
            strcpy(d->stations[found].location, tmp.location);
            strcpy(d->stations[found].type, tmp.type);
            save_all(d);
            printf("修改成功。\n");
            break;
        case 4:
            print_stations(d);
            if (!read_int("输入要删除的站点编号: ", &id)) break;
            found = -1;
            for (i = 0; i < d->station_count; ++i) {
                if (d->stations[i].id == id) { found = i; break; }
            }
            if (found < 0) { printf("未找到编号 %d 的站点。\n", id); break; }
            if (!read_confirm("确认删除该站点及其关联记录？[y/N]: ")) break;
            {
                int keep = 0;
                for (i = 0; i < d->record_count; ++i) {
                    if (d->records[i].station_id != id) {
                        d->records[keep++] = d->records[i];
                    }
                }
                d->record_count = keep;
            }
            for (i = found; i < d->station_count - 1; ++i) {
                d->stations[i] = d->stations[i + 1];
            }
            d->station_count--;
            save_all(d);
            printf("已删除。\n");
            break;
        default:
            printf("无效选项。\n");
            break;
        }
        if (choice != 1) pause_enter();
    }
}

/* ---------------- 模块 3：监测数据录入 ---------------- */

static void m3_entry(AppData *d)
{
    Record r;
    int id, i;
    const Threshold *t;
    char manual_time[TIME_LEN];

    print_sep("监测数据录入");
    if (d->station_count == 0) {
        printf("请先到“监测站点管理”新增站点。\n");
        pause_enter();
        return;
    }
    if (d->limit_count == 0) {
        printf("请先到“系统设置”添加监测项目阈值。\n");
        pause_enter();
        return;
    }
    if (d->record_count >= MAX_RECORDS) {
        printf("记录已满（最多 %d 条），请先清理数据。\n", MAX_RECORDS);
        pause_enter();
        return;
    }

    print_stations(d);
    if (!read_int("选择站点编号: ", &id)) return;
    if (!find_station(d, id)) { printf("站点编号不存在。\n"); pause_enter(); return; }

    print_sub("可选监测项目（编号）");
    for (i = 0; i < d->limit_count; ++i) {
        printf("  %d. %-10s 上限 %.6g %s\n",
               i + 1, d->limits[i].item, d->limits[i].limit, d->limits[i].unit);
    }
    if (!read_int("选择监测项目编号: ", &i)) return;
    if (i < 1 || i > d->limit_count) { printf("项目编号无效。\n"); pause_enter(); return; }
    t = &d->limits[i - 1];

    memset(&r, 0, sizeof(r));
    r.id = d->next_record_id;
    r.station_id = id;
    strcpy(r.item, t->item);
    strcpy(r.unit, t->unit);
    if (!read_double("输入监测数值: ", &r.value)) return;
    r.alert = compute_alert(d, r.item, r.value);

    printf("记录时间格式 YYYY-MM-DD HH:MM，直接回车使用当前时间。\n");
    if (!read_text("时间(可留空): ", manual_time, sizeof(manual_time), 1)) return;
    if (manual_time[0]) {
        strncpy(r.datetime, manual_time, TIME_LEN - 1);
        r.datetime[TIME_LEN - 1] = '\0';
    } else {
        now_string(r.datetime, sizeof(r.datetime));
    }

    d->records[d->record_count++] = r;
    d->next_record_id++;
    save_all(d);
    printf("录入成功！记录编号 %d，状态：%s\n", r.id, r.alert ? "超标（已生成预警）" : "正常");
    if (r.alert) {
        printf("  提示：%s 的 %s = %.6g %s 超过阈值 %.6g %s\n",
               station_name(d, id), r.item, r.value, r.unit, t->limit, t->unit);
    }
    pause_enter();
}

/* ---------------- 模块 4：数据查询与明细 ---------------- */

static void print_records(const AppData *d, const Record *list, int n)
{
    int i;
    if (n == 0) {
        printf("  （无符合条件的记录）\n");
        return;
    }
    printf("  %-6s %-16s %-10s %-12s %-8s %-18s %s\n",
           "编号", "站点", "项目", "数值", "状态", "时间", "预警处理");
    for (i = 0; i < n; ++i) {
        printf("  %-6d %-16s %-10s %-12.6g %-8s %-18s %s\n",
               list[i].id, station_name(d, list[i].station_id),
               list[i].item, list[i].value,
               list[i].alert ? "超标" : "正常",
               list[i].datetime,
               list[i].alert ? (list[i].handled ? "已处理" : "待处理") : "-");
    }
    printf("  共 %d 条\n", n);
}

static void m4_query(const AppData *d)
{
    int choice, id, i, n = 0;
    char kw[NAME_LEN];
    char date[TIME_LEN];
    Record *filtered;

    if (d->record_count == 0) {
        print_sep("数据查询与明细");
        printf("暂无数据。\n");
        pause_enter();
        return;
    }
    filtered = (Record *)malloc(sizeof(Record) * (size_t)d->record_count);
    if (!filtered) { printf("内存分配失败。\n"); return; }

    for (;;) {
        print_sep("数据查询与明细");
        printf("  1. 全部记录\n  2. 按站点查询\n  3. 按项目查询\n  4. 按日期前缀查询（如 2026-12）\n  0. 返回上级\n");
        if (!read_int("请选择 [0-4]: ", &choice)) break;
        if (choice == 0) break;

        n = 0;
        switch (choice) {
        case 1:
            for (i = 0; i < d->record_count; ++i) filtered[n++] = d->records[i];
            break;
        case 2:
            print_stations(d);
            if (!read_int("站点编号: ", &id)) break;
            for (i = 0; i < d->record_count; ++i) {
                if (d->records[i].station_id == id) filtered[n++] = d->records[i];
            }
            break;
        case 3:
            if (!read_text("项目名称: ", kw, sizeof(kw), 0)) break;
            for (i = 0; i < d->record_count; ++i) {
                if (strcmp(d->records[i].item, kw) == 0) filtered[n++] = d->records[i];
            }
            break;
        case 4:
            if (!read_text("日期前缀: ", date, sizeof(date), 0)) break;
            for (i = 0; i < d->record_count; ++i) {
                if (strncmp(d->records[i].datetime, date, strlen(date)) == 0) {
                    filtered[n++] = d->records[i];
                }
            }
            break;
        default:
            printf("无效选项。\n");
            break;
        }
        if (choice >= 1 && choice <= 4) {
            print_records(d, filtered, n);
            pause_enter();
        }
    }
    free(filtered);
}

/* ---------------- 模块 5：统计分析 ---------------- */

static void m5_analysis(const AppData *d)
{
    int i, j, alerts, handled;
    Stat overall, item_stat;
    int item_alerts;

    print_sep("统计分析");
    if (d->record_count == 0) {
        printf("暂无数据可供统计。\n");
        pause_enter();
        return;
    }

    alerts = count_alerts(d, &handled);
    stat_init(&overall);
    for (i = 0; i < d->record_count; ++i) stat_add(&overall, d->records[i].value);

    print_sub("总体概况");
    printf("  记录 %d 条 | 平均 %.6g | 最小 %.6g | 最大 %.6g | 超标率 %.2f%%\n",
           overall.count, overall.sum / overall.count, overall.min, overall.max,
           alerts * 100.0 / overall.count);

    print_sub("按监测项目统计");
    printf("  %-12s %-6s %-12s %-12s %-12s %-8s\n",
           "项目", "条数", "平均值", "最小值", "最大值", "超标数");
    for (j = 0; j < d->limit_count; ++j) {
        stat_init(&item_stat);
        item_alerts = 0;
        for (i = 0; i < d->record_count; ++i) {
            if (strcmp(d->records[i].item, d->limits[j].item) == 0) {
                stat_add(&item_stat, d->records[i].value);
                if (d->records[i].alert) item_alerts++;
            }
        }
        if (item_stat.count > 0) {
            printf("  %-12s %-6d %-12.6g %-12.6g %-12.6g %-8d\n",
                   d->limits[j].item, item_stat.count,
                   item_stat.sum / item_stat.count,
                   item_stat.min, item_stat.max, item_alerts);
        }
    }

    print_sub("按站点统计");
    printf("  %-20s %-6s %-12s %s\n", "站点", "条数", "平均值", "超标数");
    for (j = 0; j < d->station_count; ++j) {
        stat_init(&item_stat);
        item_alerts = 0;
        for (i = 0; i < d->record_count; ++i) {
            if (d->records[i].station_id == d->stations[j].id) {
                stat_add(&item_stat, d->records[i].value);
                if (d->records[i].alert) item_alerts++;
            }
        }
        if (item_stat.count > 0) {
            printf("  %-20s %-6d %-12.6g %d\n",
                   d->stations[j].name, item_stat.count,
                   item_stat.sum / item_stat.count, item_alerts);
        }
    }
    pause_enter();
}

/* ---------------- 模块 6：超标预警管理 ---------------- */

static void m6_alerts(AppData *d)
{
    int choice, id, i, alerts, handled, found;

    for (;;) {
        alerts = count_alerts(d, &handled);
        print_sep("超标预警管理");
        printf("  预警总数 %d（已处理 %d，待处理 %d）\n", alerts, handled, alerts - handled);
        printf("  1. 查看全部预警\n  2. 查看待处理预警\n  3. 标记预警为已处理\n  4. 全部标记为已处理\n  0. 返回上级\n");
        if (!read_int("请选择 [0-4]: ", &choice)) break;
        if (choice == 0) break;

        switch (choice) {
        case 1:
        case 2:
            print_sub(choice == 1 ? "全部预警" : "待处理预警");
            found = 0;
            for (i = 0; i < d->record_count; ++i) {
                const Record *r = &d->records[i];
                if (r->alert && (choice == 1 || !r->handled)) {
                    const Threshold *t = find_limit(d, r->item);
                    printf("  记录 %-5d | %-16s | %-10s = %-10.6g %-8s | %s | %s\n",
                           r->id, station_name(d, r->station_id), r->item,
                           r->value, r->unit, r->datetime,
                           r->handled ? "已处理" : "待处理");
                    if (t) printf("       阈值上限：%.6g %s\n", t->limit, t->unit);
                    found++;
                }
            }
            if (!found) printf("  （无）\n");
            pause_enter();
            break;
        case 3:
            if (!read_int("输入要处理的预警记录编号: ", &id)) break;
            found = -1;
            for (i = 0; i < d->record_count; ++i) {
                if (d->records[i].id == id) { found = i; break; }
            }
            if (found < 0 || !d->records[found].alert) {
                printf("未找到编号为 %d 的预警记录。\n", id);
            } else {
                d->records[found].handled = 1;
                save_all(d);
                printf("已标记为已处理。\n");
            }
            pause_enter();
            break;
        case 4:
            for (i = 0; i < d->record_count; ++i) {
                if (d->records[i].alert) d->records[i].handled = 1;
            }
            save_all(d);
            printf("全部预警已标记为已处理。\n");
            pause_enter();
            break;
        default:
            printf("无效选项。\n");
            break;
        }
    }
}

/* ---------------- 模块 7：报表中心 ---------------- */

static void m7_reports(const AppData *d)
{
    FILE *fp;
    int i, j, alerts, handled;
    Stat s, st;
    char now[TIME_LEN];

    print_sep("报表中心");
    fp = fopen(FILE_REPORT, "w");
    if (!fp) { printf("无法生成报表文件 %s。\n", FILE_REPORT); pause_enter(); return; }

    now_string(now, sizeof(now));
    alerts = count_alerts(d, &handled);
    fprintf(fp, "环境监测数据统计报表\n");
    fprintf(fp, "生成时间：%s\n", now);
    fprintf(fp, "========================================\n");
    fprintf(fp, "站点数：%d  记录数：%d  预警数：%d（已处理 %d）\n\n",
            d->station_count, d->record_count, alerts, handled);

    fprintf(fp, "[监测站点]\n");
    for (i = 0; i < d->station_count; ++i) {
        fprintf(fp, "  %d. %s | %s | %s\n", d->stations[i].id,
                d->stations[i].name, d->stations[i].location, d->stations[i].type);
    }

    stat_init(&s);
    for (i = 0; i < d->record_count; ++i) stat_add(&s, d->records[i].value);
    fprintf(fp, "\n[总体统计]\n");
    if (s.count > 0) {
        fprintf(fp, "  平均：%.6g  最小：%.6g  最大：%.6g  超标率：%.2f%%\n",
                s.sum / s.count, s.min, s.max, alerts * 100.0 / s.count);
    }

    fprintf(fp, "\n[分项目统计]\n");
    for (j = 0; j < d->limit_count; ++j) {
        int cnt = 0, al = 0;
        stat_init(&st);
        for (i = 0; i < d->record_count; ++i) {
            if (strcmp(d->records[i].item, d->limits[j].item) == 0) {
                stat_add(&st, d->records[i].value);
                if (d->records[i].alert) al++;
                cnt++;
            }
        }
        if (cnt > 0) {
            fprintf(fp, "  %-10s 条数 %-4d 平均 %-12.6g 最小 %-12.6g 最大 %-12.6g 超标 %d（阈值 %.6g %s）\n",
                    d->limits[j].item, cnt, st.sum / st.count, st.min, st.max,
                    al, d->limits[j].limit, d->limits[j].unit);
        }
    }

    fprintf(fp, "\n[超标预警明细]\n");
    for (i = 0; i < d->record_count; ++i) {
        const Record *r = &d->records[i];
        if (r->alert) {
            fprintf(fp, "  记录 %d | %s | %s = %.6g %s | %s | %s\n",
                    r->id, station_name(d, r->station_id), r->item,
                    r->value, r->unit, r->datetime,
                    r->handled ? "已处理" : "待处理");
        }
    }
    fclose(fp);
    printf("报表已生成：%s\n", FILE_REPORT);
    pause_enter();
}

/* ---------------- 模块 8：系统设置与数据管理 ---------------- */

static void m8_settings(AppData *d)
{
    int choice, i;
    char item[NAME_LEN], unit[UNIT_LEN];
    double limit;

    for (;;) {
        print_sep("系统设置与数据管理");
        printf("  1. 查看监测项目阈值\n  2. 修改阈值\n  3. 新增监测项目\n  4. 导出 CSV 明细\n");
        printf("  5. 重新从文件加载\n  6. 清空全部数据\n  0. 返回上级\n");
        if (!read_int("请选择 [0-6]: ", &choice)) break;
        if (choice == 0) break;

        switch (choice) {
        case 1:
            print_sub("监测项目阈值");
            printf("  %-12s %-12s %s\n", "项目", "上限阈值", "单位");
            for (i = 0; i < d->limit_count; ++i) {
                printf("  %-12s %-12.6g %s\n",
                       d->limits[i].item, d->limits[i].limit, d->limits[i].unit);
            }
            pause_enter();
            break;
        case 2:
            if (!read_text("输入要修改的项目名称: ", item, sizeof(item), 0)) break;
            for (i = 0; i < d->limit_count; ++i) {
                if (strcmp(d->limits[i].item, item) == 0) break;
            }
            if (i >= d->limit_count) { printf("未找到该项目。\n"); break; }
            if (!read_double("新上限阈值: ", &limit)) break;
            if (!read_text("新单位(直接回车保持原值): ", unit, sizeof(unit), 1)) break;
            d->limits[i].limit = limit;
            if (unit[0]) strcpy(d->limits[i].unit, unit);
            recompute_alerts(d);
            save_all(d);
            printf("阈值已更新，预警已重新计算。\n");
            pause_enter();
            break;
        case 3:
            if (d->limit_count >= MAX_ITEMS) { printf("项目数已达上限。\n"); break; }
            if (!read_text("项目名称: ", item, sizeof(item), 0)) break;
            if (find_limit(d, item)) { printf("该项目已存在。\n"); break; }
            if (!read_double("上限阈值: ", &limit)) break;
            if (!read_text("单位: ", unit, sizeof(unit), 0)) break;
            strcpy(d->limits[d->limit_count].item, item);
            d->limits[d->limit_count].limit = limit;
            strcpy(d->limits[d->limit_count].unit, unit);
            d->limit_count++;
            recompute_alerts(d);
            save_all(d);
            printf("新增项目成功。\n");
            pause_enter();
            break;
        case 4:
            {
                FILE *fp = fopen("env_data.csv", "w");
                if (!fp) { printf("无法创建 env_data.csv。\n"); break; }
                fprintf(fp, "编号,站点,项目,数值,单位,时间,状态,预警处理\n");
                for (i = 0; i < d->record_count; ++i) {
                    const Record *r = &d->records[i];
                    fprintf(fp, "%d,%s,%s,%.6g,%s,%s,%s,%s\n",
                            r->id, station_name(d, r->station_id), r->item,
                            r->value, r->unit, r->datetime,
                            r->alert ? "超标" : "正常",
                            r->alert ? (r->handled ? "已处理" : "待处理") : "-");
                }
                fclose(fp);
                printf("已导出 env_data.csv（%d 条）。\n", d->record_count);
            }
            pause_enter();
            break;
        case 5:
            load_all(d);
            printf("已从本地文件重新加载数据。\n");
            pause_enter();
            break;
        case 6:
            if (!read_confirm("确认清空所有站点与记录（保留阈值设置）？[y/N]: ")) break;
            d->station_count = 0;
            d->record_count = 0;
            d->next_station_id = 1;
            d->next_record_id = 1;
            save_all(d);
            printf("已清空全部站点与记录。\n");
            pause_enter();
            break;
        default:
            printf("无效选项。\n");
            break;
        }
    }
}

/* ---------------- 主菜单 ---------------- */

static void show_menu(void)
{
    print_sep("环境监测数据记录与统计分析系统 · 控制台版");
    printf("  【监测业务】\n");
    printf("   1. 总览驾驶舱        2. 监测站点管理\n");
    printf("   3. 监测数据录入      4. 数据查询与明细\n");
    printf("  【分析与预警】\n");
    printf("   5. 统计分析          6. 超标预警管理\n");
    printf("  【输出与配置】\n");
    printf("   7. 报表中心          8. 系统设置与数据管理\n");
    printf("   0. 退出\n");
}

int main(void)
{
    AppData data;
    int choice;
    int alerts, handled;

    init_console();
    load_all(&data);
    alerts = count_alerts(&data, &handled);

    printf("本地数据已就绪：站点 %d · 记录 %d · 预警 %d（待处理 %d）\n",
           data.station_count, data.record_count, alerts, alerts - handled);

    for (;;) {
        show_menu();
        if (!read_int("请选择 [0-8]: ", &choice)) break;
        if (choice == 0) {
            printf("已退出，数据已保存在本地文件。\n");
            break;
        }
        switch (choice) {
        case 1: m1_overview(&data);  break;
        case 2: m2_stations(&data);  break;
        case 3: m3_entry(&data);     break;
        case 4: m4_query(&data);     break;
        case 5: m5_analysis(&data);  break;
        case 6: m6_alerts(&data);    break;
        case 7: m7_reports(&data);   break;
        case 8: m8_settings(&data);  break;
        default: printf("无效选项，请输入 0-8 之间的数字。\n"); break;
        }
    }
    return 0;
}
