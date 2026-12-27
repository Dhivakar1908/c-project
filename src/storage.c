#include "ews.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void trim_whitespace(char *s) {
    if (!s) return;
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\r' || s[len - 1] == '\n' ||
                       s[len - 1] == ' '  || s[len - 1] == '\t')) {
        s[--len] = '\0';
    }
    char *start = s;
    while (*start == ' ' || *start == '\t') start++;
    if (start != s) {
        memmove(s, start, strlen(start) + 1);
    }
}

/* Simple CSV line splitter supporting double-quoted fields */
static int split_csv_line(char *line, char *fields[], int max_fields) {
    int count = 0;
    char *p = line;

    while (count < max_fields) {
        fields[count] = p;
        char *dst = p;
        bool in_quotes = false;

        if (*p == '"') {
            in_quotes = true;
            p++;
        }

        while (*p != '\0') {
            if (in_quotes) {
                if (*p == '"') {
                    if (*(p + 1) == '"') {
                        *dst++ = '"';
                        p += 2;
                    } else {
                        in_quotes = false;
                        p++;
                    }
                } else {
                    *dst++ = *p++;
                }
            } else {
                if (*p == ',') {
                    p++;
                    break;
                }
                *dst++ = *p++;
            }
        }

        bool had_comma = (p > line && *(p - 1) == ',');
        *dst = '\0';
        trim_whitespace(fields[count]);
        count++;

        if (*p == '\0' && !had_comma) break;
        if (*p == '\0' && had_comma && count < max_fields) {
            fields[count++] = p;
            break;
        }
    }
    return count;
}

static void write_csv_escaped(FILE *fp, const char *s) {
    bool need_quote = false;
    for (const char *p = s; *p; p++) {
        if (*p == ',' || *p == '"' || *p == '\n' || *p == '\r') {
            need_quote = true;
            break;
        }
    }
    if (!need_quote) {
        fputs(s, fp);
        return;
    }
    fputc('"', fp);
    for (const char *p = s; *p; p++) {
        if (*p == '"') fputc('"', fp);
        fputc(*p, fp);
    }
    fputc('"', fp);
}

static bool parse_strict_double(const char *s, double *out) {
    if (!s || *s == '\0') return false;
    char *end = NULL;
    errno = 0;
    double val = strtod(s, &end);
    if (errno != 0 || end == s) return false;
    while (*end == ' ' || *end == '\t') end++;
    if (*end != '\0') return false;
    *out = val;
    return true;
}

static bool parse_strict_int(const char *s, int *out) {
    if (!s || *s == '\0') return false;
    char *end = NULL;
    errno = 0;
    long val = strtol(s, &end, 10);
    if (errno != 0 || end == s) return false;
    while (*end == ' ' || *end == '\t') end++;
    if (*end != '\0') return false;
    *out = (int)val;
    return true;
}

static void parse_meta_line(EWSSystem *sys, char *line) {
    char *fields[16];
    int n = split_csv_line(line, fields, 16);
    for (int i = 1; i < n; i++) {
        if (strncmp(fields[i], "num_subjects=", 13) == 0) {
            int val = 0;
            if (parse_strict_int(fields[i] + 13, &val) && val >= 1 && val <= MAX_SUBJECTS) {
                sys->num_subjects = val;
            }
        } else if (strncmp(fields[i], "num_assessments=", 16) == 0) {
            int val = 0;
            if (parse_strict_int(fields[i] + 16, &val) && val >= 1 && val <= MAX_ASSESSMENTS) {
                sys->num_assessments = val;
            }
        } else if (strncmp(fields[i], "max_marks=", 10) == 0) {
            char *tok = strtok(fields[i] + 10, ";");
            int idx = 0;
            while (tok && idx < MAX_SUBJECTS) {
                double mm = 100.0;
                if (parse_strict_double(tok, &mm) && mm > 0.0) {
                    sys->subjects[idx].max_marks = mm;
                }
                idx++;
                tok = strtok(NULL, ";");
            }
        } else if (strncmp(fields[i], "assess_names=", 13) == 0) {
            char *tok = strtok(fields[i] + 13, ";");
            int idx = 0;
            while (tok && idx < MAX_ASSESSMENTS) {
                snprintf(sys->assess_names[idx], MAX_ASSESS_NAME, "%s", tok);
                idx++;
                tok = strtok(NULL, ";");
            }
        }
    }
}

bool ews_load_csv(EWSSystem *sys, const char *filepath, char *err_buf, size_t err_size) {
    FILE *fp = fopen(filepath, "r");
    if (!fp) {
        snprintf(err_buf, err_size, "Could not open file '%s'.", filepath);
        return false;
    }

    EWSSystem temp = *sys;
    temp.student_count = 0;

    char line[MAX_LINE_LEN];
    bool has_meta = false;
    bool header_seen = false;
    int line_no = 0;
    int skipped = 0;

    while (fgets(line, sizeof(line), fp)) {
        line_no++;
        trim_whitespace(line);
        if (line[0] == '\0') continue;

        /* Skip optional UTF-8 BOM */
        char *cursor = line;
        if ((unsigned char)cursor[0] == 0xEF &&
            (unsigned char)cursor[1] == 0xBB &&
            (unsigned char)cursor[2] == 0xBF) {
            cursor += 3;
        }

        if (strncmp(cursor, "#EWS_META", 9) == 0) {
            parse_meta_line(&temp, cursor);
            has_meta = true;
            continue;
        }
        if (cursor[0] == '#') continue;

        char *fields[5 + MAX_SUBJECTS * MAX_ASSESSMENTS + 4];
        int max_f = 5 + MAX_SUBJECTS * MAX_ASSESSMENTS + 4;
        int ncols = split_csv_line(cursor, fields, max_f);

        if (!header_seen) {
            header_seen = true;
            if (ncols < 6) {
                fclose(fp);
                snprintf(err_buf, err_size, "Invalid CSV header on line %d (expected >= 6 columns).", line_no);
                return false;
            }
            int mark_cols = ncols - 5;
            if (!has_meta) {
                if (mark_cols % temp.num_assessments == 0 &&
                    mark_cols / temp.num_assessments >= 1 &&
                    mark_cols / temp.num_assessments <= MAX_SUBJECTS) {
                    temp.num_subjects = mark_cols / temp.num_assessments;
                } else if (mark_cols >= 1 && mark_cols <= MAX_SUBJECTS) {
                    temp.num_assessments = 1;
                    temp.num_subjects = mark_cols;
                } else {
                    fclose(fp);
                    snprintf(err_buf, err_size, "Header mark column count (%d) does not match subject/assessment limits.", mark_cols);
                    return false;
                }
            } else {
                if (mark_cols != temp.num_subjects * temp.num_assessments) {
                    fclose(fp);
                    snprintf(err_buf, err_size,
                             "Header mark columns (%d) do not match metadata (%d subjects x %d assessments).",
                             mark_cols, temp.num_subjects, temp.num_assessments);
                    return false;
                }
            }

            /* Extract subject names from the first assessment column of each subject */
            for (int j = 0; j < temp.num_subjects; j++) {
                const char *col_hdr = fields[5 + j * temp.num_assessments];
                char subj_name[MAX_SUBJ_NAME];
                snprintf(subj_name, sizeof(subj_name), "%s", col_hdr);
                if (temp.num_assessments > 1) {
                    char *us = strrchr(subj_name, '_');
                    if (us && us != subj_name) {
                        *us = '\0';
                    }
                }
                snprintf(temp.subjects[j].name, MAX_SUBJ_NAME, "%s", subj_name);
                if (temp.subjects[j].max_marks <= 0.0) {
                    temp.subjects[j].max_marks = 100.0;
                }
            }
            continue;
        }

        if (temp.student_count >= MAX_STUDENTS) {
            skipped++;
            continue;
        }

        int expected_cols = 5 + temp.num_subjects * temp.num_assessments;
        if (ncols < expected_cols) {
            skipped++;
            continue;
        }

        Student st;
        memset(&st, 0, sizeof(st));
        snprintf(st.id, sizeof(st.id), "%s", fields[0]);
        snprintf(st.name, sizeof(st.name), "%s", fields[1]);
        snprintf(st.department, sizeof(st.department), "%s", fields[2]);

        int sem = 1;
        double att = 0.0;
        if (st.id[0] == '\0' || st.name[0] == '\0' ||
            !parse_strict_int(fields[3], &sem) || sem < 1 || sem > 12 ||
            !parse_strict_double(fields[4], &att) || att < 0.0 || att > 100.0) {
            skipped++;
            continue;
        }
        st.semester = sem;
        st.attendance = att;

        bool marks_ok = true;
        for (int j = 0; j < temp.num_subjects && marks_ok; j++) {
            double max_m = temp.subjects[j].max_marks;
            for (int a = 0; a < temp.num_assessments; a++) {
                double mval = 0.0;
                int cidx = 5 + j * temp.num_assessments + a;
                if (!parse_strict_double(fields[cidx], &mval) || mval < 0.0 || mval > max_m) {
                    marks_ok = false;
                    break;
                }
                st.marks[j][a] = mval;
            }
        }
        if (!marks_ok || ews_find_student(&temp, st.id) >= 0) {
            skipped++;
            continue;
        }

        temp.students[temp.student_count++] = st;
    }

    fclose(fp);

    if (!header_seen || temp.student_count == 0) {
        snprintf(err_buf, err_size, "No valid student records found in '%s'.", filepath);
        return false;
    }

    ews_analyze_all(&temp);
    *sys = temp;

    if (skipped > 0) {
        snprintf(err_buf, err_size, "Loaded %d student(s); skipped %d invalid/duplicate row(s).",
                 sys->student_count, skipped);
    } else {
        err_buf[0] = '\0';
    }
    return true;
}

bool ews_save_csv(const EWSSystem *sys, const char *filepath, char *err_buf, size_t err_size) {
    FILE *fp = fopen(filepath, "w");
    if (!fp) {
        snprintf(err_buf, err_size, "Could not open '%s' for writing.", filepath);
        return false;
    }

    /* Self-describing metadata line */
    fprintf(fp, "#EWS_META,num_subjects=%d,num_assessments=%d,max_marks=",
            sys->num_subjects, sys->num_assessments);
    for (int j = 0; j < sys->num_subjects; j++) {
        fprintf(fp, "%s%.2f", (j > 0 ? ";" : ""), sys->subjects[j].max_marks);
    }
    fprintf(fp, ",assess_names=");
    for (int a = 0; a < sys->num_assessments; a++) {
        fprintf(fp, "%s%s", (a > 0 ? ";" : ""), sys->assess_names[a]);
    }
    fprintf(fp, "\n");

    /* Header row */
    fprintf(fp, "ID,Name,Department,Semester,Attendance");
    for (int j = 0; j < sys->num_subjects; j++) {
        for (int a = 0; a < sys->num_assessments; a++) {
            fprintf(fp, ",");
            if (sys->num_assessments > 1) {
                char col[MAX_SUBJ_NAME + MAX_ASSESS_NAME + 2];
                snprintf(col, sizeof(col), "%s_%s", sys->subjects[j].name, sys->assess_names[a]);
                write_csv_escaped(fp, col);
            } else {
                write_csv_escaped(fp, sys->subjects[j].name);
            }
        }
    }
    fprintf(fp, "\n");

    /* Student rows */
    for (int i = 0; i < sys->student_count; i++) {
        const Student *st = &sys->students[i];
        write_csv_escaped(fp, st->id);
        fputc(',', fp);
        write_csv_escaped(fp, st->name);
        fputc(',', fp);
        write_csv_escaped(fp, st->department);
        fprintf(fp, ",%d,%.2f", st->semester, st->attendance);
        for (int j = 0; j < sys->num_subjects; j++) {
            for (int a = 0; a < sys->num_assessments; a++) {
                fprintf(fp, ",%.2f", st->marks[j][a]);
            }
        }
        fputc('\n', fp);
    }

    fclose(fp);
    err_buf[0] = '\0';
    return true;
}

bool ews_export_report(const EWSSystem *sys, const char *filepath, char *err_buf, size_t err_size) {
    FILE *fp = fopen(filepath, "w");
    if (!fp) {
        snprintf(err_buf, err_size, "Could not open '%s' for writing.", filepath);
        return false;
    }
    ui_write_full_report(sys, fp);
    fclose(fp);
    err_buf[0] = '\0';
    return true;
}

bool ews_export_attention_csv(const EWSSystem *sys, const char *filepath, char *err_buf, size_t err_size) {
    FILE *fp = fopen(filepath, "w");
    if (!fp) {
        snprintf(err_buf, err_size, "Could not open '%s' for writing.", filepath);
        return false;
    }

    fprintf(fp, "Priority,ID,Name,Department,Semester,Attendance_Pct,Overall_Pct,Grade,"
                "Category,Severity,Risk_Score,Trend_Delta,StdDev,Risk_Flags,Primary_Recommendation\n");

    int indices[MAX_STUDENTS];
    int count = ews_get_attention_indices(sys, indices, RISK_NONE);

    for (int k = 0; k < count; k++) {
        const Student *st = &sys->students[indices[k]];
        char flags_buf[160];
        ews_format_risk_flags(st->risk_flags, flags_buf, sizeof(flags_buf));

        fprintf(fp, "%d,", k + 1);
        write_csv_escaped(fp, st->id);
        fputc(',', fp);
        write_csv_escaped(fp, st->name);
        fputc(',', fp);
        write_csv_escaped(fp, st->department);
        fprintf(fp, ",%d,%.2f,%.2f,%s,%s,%s,%d,%+.2f,%.2f,",
                st->semester, st->attendance, st->overall_pct, st->grade,
                ews_category_name(st->category), ews_severity_name(st->severity),
                st->risk_score, st->avg_delta, st->subject_stddev);
        write_csv_escaped(fp, flags_buf);
        fputc(',', fp);
        write_csv_escaped(fp, (st->rec_count > 0) ? st->recommendations[0] : "");
        fputc('\n', fp);
    }

    fclose(fp);
    err_buf[0] = '\0';
    return true;
}
