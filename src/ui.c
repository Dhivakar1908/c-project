#include "ews.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void flush_line(void) {
    int c;
    while ((c = getchar()) != '\n' && c != EOF) {
        /* discard remaining characters */
    }
}

static bool read_raw_line(char *buf, size_t size) {
    if (!fgets(buf, (int)size, stdin)) {
        return false;
    }
    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') {
        buf[--len] = '\0';
    } else {
        flush_line();
    }
    if (len > 0 && buf[len - 1] == '\r') {
        buf[--len] = '\0';
    }
    return true;
}

static void trim_inplace(char *s) {
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '\t')) {
        s[--len] = '\0';
    }
    char *start = s;
    while (*start == ' ' || *start == '\t') start++;
    if (start != s) memmove(s, start, strlen(start) + 1);
}

void ui_clear_screen(void) {
    /* Portable newline separator so output history remains readable in all terminals */
    printf("\n");
}

void ui_pause(void) {
    printf("\nPress Enter to continue...");
    fflush(stdout);
    char dummy[8];
    if (!fgets(dummy, sizeof(dummy), stdin)) {
        return;
    }
    size_t len = strlen(dummy);
    if (len > 0 && dummy[len - 1] != '\n') {
        flush_line();
    }
}

int ui_read_int(const char *prompt, int min_val, int max_val) {
    char buf[128];
    for (;;) {
        printf("%s", prompt);
        fflush(stdout);
        if (!read_raw_line(buf, sizeof(buf))) {
            return min_val;
        }
        trim_inplace(buf);
        char *end = NULL;
        errno = 0;
        long val = strtol(buf, &end, 10);
        if (errno == 0 && end != buf && *end == '\0' && val >= min_val && val <= max_val) {
            return (int)val;
        }
        printf("  [!] Please enter a whole number between %d and %d.\n", min_val, max_val);
    }
}

double ui_read_double(const char *prompt, double min_val, double max_val) {
    char buf[128];
    for (;;) {
        printf("%s", prompt);
        fflush(stdout);
        if (!read_raw_line(buf, sizeof(buf))) {
            return min_val;
        }
        trim_inplace(buf);
        char *end = NULL;
        errno = 0;
        double val = strtod(buf, &end);
        if (errno == 0 && end != buf && *end == '\0' && val >= min_val && val <= max_val) {
            return val;
        }
        printf("  [!] Please enter a number between %.2f and %.2f.\n", min_val, max_val);
    }
}

void ui_read_string(const char *prompt, char *buf, size_t buf_size, bool allow_empty) {
    for (;;) {
        printf("%s", prompt);
        fflush(stdout);
        if (!read_raw_line(buf, buf_size)) {
            buf[0] = '\0';
            return;
        }
        trim_inplace(buf);
        if (buf[0] != '\0' || allow_empty) {
            return;
        }
        printf("  [!] This field cannot be empty.\n");
    }
}

bool ui_confirm(const char *prompt) {
    char buf[32];
    printf("%s (y/n): ", prompt);
    fflush(stdout);
    if (!read_raw_line(buf, sizeof(buf))) return false;
    trim_inplace(buf);
    return (buf[0] == 'y' || buf[0] == 'Y');
}

static void print_rule(FILE *out, char ch, int width) {
    for (int i = 0; i < width; i++) fputc(ch, out);
    fputc('\n', out);
}

static void print_bar(FILE *out, int value, int total, int bar_width) {
    int filled = 0;
    if (total > 0) {
        filled = (int)((double)value / (double)total * bar_width + 0.5);
    }
    if (filled > bar_width) filled = bar_width;
    fputc('[', out);
    for (int i = 0; i < bar_width; i++) {
        fputc((i < filled) ? '#' : '.', out);
    }
    fputc(']', out);
}

static void print_wrapped(FILE *out, const char *prefix, const char *text, int max_width) {
    int prefix_len = (int)strlen(prefix);
    int content_width = max_width - prefix_len;
    if (content_width < 25) content_width = 25;

    const char *p = text;
    bool first_line = true;
    while (*p != '\0') {
        if (first_line) {
            fprintf(out, "%s", prefix);
            first_line = false;
        } else {
            fprintf(out, "%*s", prefix_len, "");
        }

        int len = (int)strlen(p);
        if (len <= content_width) {
            fprintf(out, "%s\n", p);
            break;
        }

        int break_pos = content_width;
        while (break_pos > 0 && p[break_pos] != ' ') {
            break_pos--;
        }
        if (break_pos == 0) {
            break_pos = content_width;
        }
        fprintf(out, "%.*s\n", break_pos, p);
        p += break_pos;
        while (*p == ' ') p++;
    }
}

void ui_print_banner(void) {
    print_rule(stdout, '=', 78);
    printf("       EARLY WARNING SYSTEM FOR STUDENT ACADEMIC PERFORMANCE (Team 1)\n");
    printf("        Attendance | Subject Analytics | Risk Detection | Guidance\n");
    print_rule(stdout, '=', 78);
}

void ui_print_main_menu(const EWSSystem *sys) {
    ClassStats stats;
    ews_compute_class_stats(sys, &stats);

    printf("\nLoaded Students: %d | Subjects: %d | Assessments/Subject: %d",
           sys->student_count, sys->num_subjects, sys->num_assessments);
    if (sys->student_count > 0) {
        printf(" | At-Risk: %d", stats.cat_counts[CAT_AT_RISK]);
    }
    printf("\n");
    print_rule(stdout, '-', 78);
    printf("  [ Student Records ]\n");
    printf("   1. Add New Student\n");
    printf("   2. View All Students (Summary Table)\n");
    printf("   3. Search / Inspect Student Report & Recommendations\n");
    printf("   4. Edit Student Details or Marks\n");
    printf("   5. Delete Student\n");
    printf("\n  [ Academic Analysis & Early Warning ]\n");
    printf("   6. Class Performance Dashboard & Category Distribution\n");
    printf("   7. Subject-Wise Performance Analytics\n");
    printf("   8. Students Requiring Academic Attention (Priority Watchlist)\n");
    printf("   9. Improvement Recommendations (All Students)\n");
    printf("\n  [ Data & Configuration ]\n");
    printf("  10. Load Students from CSV File\n");
    printf("  11. Save Students to CSV File\n");
    printf("  12. Export Full Text Report & Attention List CSV\n");
    printf("  13. Configure Subjects / Assessments\n");
    printf("  14. View / Customize Risk Thresholds & Rules\n");
    printf("   0. Exit\n");
    print_rule(stdout, '-', 78);
}

static void write_all_students_table(const EWSSystem *sys, FILE *out) {
    fprintf(out, "\nALL STUDENTS SUMMARY (%d total)\n", sys->student_count);
    print_rule(out, '=', 92);
    fprintf(out, "%-9s %-20s %-6s %3s %7s %8s %5s %-10s %5s  %s\n",
            "ID", "Name", "Dept", "Sem", "Attend", "Overall", "Grade", "Category", "Risk", "Flags");
    print_rule(out, '-', 92);

    if (sys->student_count == 0) {
        fprintf(out, "  (No student records loaded.)\n");
        print_rule(out, '=', 92);
        return;
    }

    for (int i = 0; i < sys->student_count; i++) {
        const Student *st = &sys->students[i];
        char flags_buf[80];
        ews_format_risk_flags(st->risk_flags, flags_buf, sizeof(flags_buf));

        fprintf(out, "%-9.9s %-20.20s %-6.6s %3d %6.1f%% %7.1f%% %-5s %-10s %5d  %s\n",
                st->id, st->name, st->department, st->semester,
                st->attendance, st->overall_pct, st->grade,
                ews_category_name(st->category), st->risk_score, flags_buf);
    }
    print_rule(out, '=', 92);
}

void ui_print_all_students(const EWSSystem *sys) {
    write_all_students_table(sys, stdout);
}

static void write_student_detail(const EWSSystem *sys, const Student *st, FILE *out) {
    char flags_buf[160];
    ews_format_risk_flags(st->risk_flags, flags_buf, sizeof(flags_buf));

    fprintf(out, "\n");
    print_rule(out, '=', 84);
    fprintf(out, "STUDENT ACADEMIC REPORT: %s (%s)\n", st->name, st->id);
    print_rule(out, '-', 84);
    fprintf(out, "Department : %-24s Semester   : %d\n", st->department, st->semester);
    fprintf(out, "Attendance : %5.1f%% %-17s Category   : %s",
            st->attendance,
            (st->attendance < sys->thresholds.attendance_critical) ? "(CRITICAL LOW)" :
            (st->attendance < sys->thresholds.attendance_warn)     ? "(LOW WARNING)"  : "(Satisfactory)",
            ews_category_name(st->category));
    if (st->severity != SEV_NONE) {
        fprintf(out, " [%s]", ews_severity_name(st->severity));
    }
    fprintf(out, "\n");
    fprintf(out, "Overall    : %.1f / %.1f (%.2f%%)    Grade / GPA: %s (%.1f / 10)\n",
            st->total_obtained, st->total_possible, st->overall_pct, st->grade, st->gpa);
    fprintf(out, "Risk Score : %d / 100                 Consistency: StdDev %.2f (%s)\n",
            st->risk_score, st->subject_stddev,
            (st->risk_flags & RISK_INCONSISTENT) ? "Inconsistent" : "Consistent");
    if (sys->num_assessments > 1) {
        char trend_buf[32];
        ews_trend_label(st->avg_delta, sys->thresholds.decline_avg_drop, trend_buf, sizeof(trend_buf));
        fprintf(out, "Trend      : %s (%s -> %s)\n",
                trend_buf, sys->assess_names[0], sys->assess_names[sys->num_assessments - 1]);
    }
    fprintf(out, "Risk Flags : %s\n", flags_buf);

    print_rule(out, '-', 84);
    fprintf(out, "%-22s %6s", "Subject", "Max");
    for (int a = 0; a < sys->num_assessments; a++) {
        fprintf(out, " %8.8s", sys->assess_names[a]);
    }
    fprintf(out, " %8s %7s", "Avg %", "Status");
    if (sys->num_assessments > 1) {
        fprintf(out, "  %s", "Trend");
    }
    fprintf(out, "\n");
    print_rule(out, '-', 84);

    for (int j = 0; j < sys->num_subjects; j++) {
        const char *status = "OK";
        if (st->subject_pct[j] < sys->thresholds.pass_marks_pct) {
            status = "FAIL";
        } else if (st->subject_pct[j] < sys->thresholds.weak_marks_pct) {
            status = "WEAK";
        } else if (st->subject_pct[j] >= sys->thresholds.excellent_overall_pct) {
            status = "TOP";
        }

        fprintf(out, "%-22.22s %6.1f", sys->subjects[j].name, sys->subjects[j].max_marks);
        for (int a = 0; a < sys->num_assessments; a++) {
            fprintf(out, " %8.1f", st->marks[j][a]);
        }
        fprintf(out, " %7.1f%% %-7s", st->subject_pct[j], status);
        if (sys->num_assessments > 1) {
            char tb[24];
            ews_trend_label(st->subject_delta[j], sys->thresholds.decline_avg_drop, tb, sizeof(tb));
            fprintf(out, " %s", tb);
        }
        fprintf(out, "\n");
    }

    print_rule(out, '-', 84);
    fprintf(out, "Strongest Subject: %s (%.1f%%) | Weakest Subject: %s (%.1f%%)\n",
            sys->subjects[st->strongest_idx].name, st->subject_pct[st->strongest_idx],
            sys->subjects[st->weakest_idx].name,   st->subject_pct[st->weakest_idx]);

    fprintf(out, "\nImprovement Recommendations:\n");
    for (int r = 0; r < st->rec_count; r++) {
        char prefix[16];
        snprintf(prefix, sizeof(prefix), "  %d. ", r + 1);
        print_wrapped(out, prefix, st->recommendations[r], 84);
    }
    print_rule(out, '=', 84);
}

void ui_print_student_detail(const EWSSystem *sys, const Student *st) {
    write_student_detail(sys, st, stdout);
}

static void write_class_dashboard(const EWSSystem *sys, const ClassStats *stats, FILE *out) {
    fprintf(out, "\nCLASS PERFORMANCE DASHBOARD\n");
    print_rule(out, '=', 78);
    if (stats->student_count == 0) {
        fprintf(out, "  (No student records loaded.)\n");
        print_rule(out, '=', 78);
        return;
    }

    fprintf(out, "Total Students       : %d\n", stats->student_count);
    fprintf(out, "Class Average        : %.2f%%   (Median: %.2f%%, StdDev: %.2f)\n",
            stats->class_average, stats->class_median, stats->class_stddev);
    fprintf(out, "Highest / Lowest     : %.2f%% / %.2f%%\n",
            stats->class_highest, stats->class_lowest);
    fprintf(out, "Average Attendance   : %.2f%%   (Below %.1f%%: %d student(s))\n",
            stats->avg_attendance, sys->thresholds.attendance_warn, stats->low_attendance_count);

    print_rule(out, '-', 78);
    fprintf(out, "PERFORMANCE CATEGORY DISTRIBUTION:\n");
    for (int c = 0; c < 4; c++) {
        int cnt = stats->cat_counts[c];
        double pct = ((double)cnt / (double)stats->student_count) * 100.0;
        fprintf(out, "  %-10s ", ews_category_name((Category)c));
        print_bar(out, cnt, stats->student_count, 32);
        fprintf(out, " %3d (%5.1f%%)\n", cnt, pct);
    }

    print_rule(out, '-', 78);
    fprintf(out, "RISK SEVERITY BREAKDOWN (At-Risk & Watchlist):\n");
    fprintf(out, "  CRITICAL: %d | HIGH: %d | MODERATE: %d | Clear (None): %d\n",
            stats->sev_counts[SEV_CRITICAL],
            stats->sev_counts[SEV_HIGH],
            stats->sev_counts[SEV_MODERATE],
            stats->sev_counts[SEV_NONE]);
    print_rule(out, '=', 78);
}

void ui_print_class_dashboard(const EWSSystem *sys, const ClassStats *stats) {
    write_class_dashboard(sys, stats, stdout);
}

static void write_subject_analytics(const EWSSystem *sys, const ClassStats *stats, FILE *out) {
    fprintf(out, "\nSUBJECT-WISE PERFORMANCE ANALYTICS\n");
    print_rule(out, '=', 92);
    if (stats->student_count == 0) {
        fprintf(out, "  (No student records loaded.)\n");
        print_rule(out, '=', 92);
        return;
    }

    fprintf(out, "%-22s %7s %7s %7s %7s %6s %6s %8s %7s\n",
            "Subject", "Avg %", "High %", "Low %", "StdDev", "Pass", "Fail", "PassRate", "Declin");
    print_rule(out, '-', 92);

    int hardest_idx = 0;
    int easiest_idx = 0;
    for (int j = 0; j < sys->num_subjects; j++) {
        const SubjectStats *ss = &stats->subj_stats[j];
        if (ss->average < stats->subj_stats[hardest_idx].average) hardest_idx = j;
        if (ss->average > stats->subj_stats[easiest_idx].average) easiest_idx = j;

        fprintf(out, "%-22.22s %6.1f%% %6.1f%% %6.1f%% %7.2f %6d %6d %7.1f%% %7d\n",
                sys->subjects[j].name, ss->average, ss->highest, ss->lowest,
                ss->stddev, ss->pass_count, ss->fail_count, ss->pass_rate,
                ss->declining_count);
    }

    print_rule(out, '-', 92);
    fprintf(out, "Highest-Scoring Subject : %s (Avg %.1f%%, Top: %s %.1f%%)\n",
            sys->subjects[easiest_idx].name,
            stats->subj_stats[easiest_idx].average,
            sys->students[stats->subj_stats[easiest_idx].highest_idx].name,
            stats->subj_stats[easiest_idx].highest);
    fprintf(out, "Most Challenging Subject: %s (Avg %.1f%%, %d fail(s), Pass Rate %.1f%%)\n",
            sys->subjects[hardest_idx].name,
            stats->subj_stats[hardest_idx].average,
            stats->subj_stats[hardest_idx].fail_count,
            stats->subj_stats[hardest_idx].pass_rate);
    print_rule(out, '=', 92);
}

void ui_print_subject_analytics(const EWSSystem *sys, const ClassStats *stats) {
    write_subject_analytics(sys, stats, stdout);
}

static void write_attention_list(const EWSSystem *sys, unsigned int filter_flag, FILE *out) {
    int indices[MAX_STUDENTS];
    int count = ews_get_attention_indices(sys, indices, filter_flag);

    const char *filter_name = "All Requiring Attention (At-Risk & Watchlist)";
    if (filter_flag == RISK_LOW_ATTENDANCE)  filter_name = "Low Attendance Only";
    else if (filter_flag == RISK_FAILED_SUBJECT) filter_name = "Failed Subject(s) Only";
    else if (filter_flag == RISK_POOR_OVERALL)   filter_name = "Poor Overall Marks Only";
    else if (filter_flag == RISK_DECLINING)      filter_name = "Declining Performance Trend";
    else if (filter_flag == RISK_INCONSISTENT)   filter_name = "Inconsistent Subject Marks";

    fprintf(out, "\nSTUDENTS REQUIRING ACADEMIC ATTENTION - %s (%d)\n", filter_name, count);
    print_rule(out, '=', 94);

    if (count == 0) {
        fprintf(out, "  No students match this risk filter.\n");
        print_rule(out, '=', 94);
        return;
    }

    fprintf(out, "%-4s %-9s %-18s %7s %7s %-9s %5s %-9s  %s\n",
            "Prio", "ID", "Name", "Attend", "Overall", "Category", "Score", "Severity", "Primary Risk Factors");
    print_rule(out, '-', 94);

    for (int k = 0; k < count; k++) {
        const Student *st = &sys->students[indices[k]];
        char flags_buf[120];
        ews_format_risk_flags(st->risk_flags, flags_buf, sizeof(flags_buf));

        fprintf(out, "#%-3d %-9.9s %-18.18s %6.1f%% %6.1f%% %-9s %5d %-9s  %s\n",
                k + 1, st->id, st->name, st->attendance, st->overall_pct,
                ews_category_name(st->category), st->risk_score,
                ews_severity_name(st->severity), flags_buf);
    }

    print_rule(out, '-', 94);
    fprintf(out, "ACTION SUMMARY & TOP RECOMMENDATIONS:\n");
    for (int k = 0; k < count; k++) {
        const Student *st = &sys->students[indices[k]];
        fprintf(out, "\n  [#%d] %s (%s) - %s [%s, Score %d]\n",
                k + 1, st->name, st->id,
                ews_category_name(st->category),
                ews_severity_name(st->severity), st->risk_score);
        for (int r = 0; r < st->rec_count; r++) {
            print_wrapped(out, "        - ", st->recommendations[r], 94);
        }
    }
    print_rule(out, '=', 94);
}

void ui_print_attention_list(const EWSSystem *sys, unsigned int filter_flag) {
    write_attention_list(sys, filter_flag, stdout);
}

static void write_recommendations_all(const EWSSystem *sys, FILE *out) {
    fprintf(out, "\nIMPROVEMENT RECOMMENDATIONS - ALL STUDENTS (%d)\n", sys->student_count);
    print_rule(out, '=', 84);
    if (sys->student_count == 0) {
        fprintf(out, "  (No student records loaded.)\n");
        print_rule(out, '=', 84);
        return;
    }

    for (int i = 0; i < sys->student_count; i++) {
        const Student *st = &sys->students[i];
        fprintf(out, "\n%s (%s) | Attend: %.1f%% | Overall: %.1f%% | %s",
                st->name, st->id, st->attendance, st->overall_pct,
                ews_category_name(st->category));
        if (st->severity != SEV_NONE) {
            fprintf(out, " [%s]", ews_severity_name(st->severity));
        }
        fprintf(out, "\n");
        for (int r = 0; r < st->rec_count; r++) {
            char prefix[16];
            snprintf(prefix, sizeof(prefix), "  %d. ", r + 1);
            print_wrapped(out, prefix, st->recommendations[r], 84);
        }
    }
    print_rule(out, '=', 84);
}

void ui_print_recommendations_all(const EWSSystem *sys) {
    write_recommendations_all(sys, stdout);
}

void ui_print_thresholds(const EWSSystem *sys) {
    const Thresholds *th = &sys->thresholds;
    printf("\nEARLY WARNING THRESHOLDS & CLASSIFICATION RULES\n");
    print_rule(stdout, '=', 78);
    printf("  Attendance Warning Threshold   : < %.1f%%\n", th->attendance_warn);
    printf("  Attendance Critical Threshold  : < %.1f%%\n", th->attendance_critical);
    printf("  Subject Pass Marks             : >= %.1f%% (Weak: < %.1f%%)\n",
           th->pass_marks_pct, th->weak_marks_pct);
    printf("  Overall At-Risk Threshold      : < %.1f%%\n", th->overall_atrisk_pct);
    printf("  Assessment Decline Warning     : drop >= %.1f pts (avg) or >= %.1f pts (subj)\n",
           th->decline_avg_drop, th->decline_subj_drop);
    printf("  Decline At-Risk Trigger        : avg drop >= %.1f pts & overall < 60%%\n",
           th->decline_atrisk_drop);
    printf("  Inconsistency (Subject StdDev) : >= %.1f pts\n", th->inconsistency_stddev);
    print_rule(stdout, '-', 78);
    printf("  CATEGORY RULES (evaluated in priority order):\n");
    printf("    1. At-Risk   : Overall < %.1f%% OR Attend < %.1f%% OR any subject < %.1f%%\n",
           th->overall_atrisk_pct, th->attendance_warn, th->pass_marks_pct);
    printf("                   OR severe declining trend (avg drop >= %.1f & overall < 60%%)\n",
           th->decline_atrisk_drop);
    printf("    2. Excellent : Not At-Risk, Overall >= %.1f%%, Attend >= %.1f%%, min subj >= %.1f%%\n",
           th->excellent_overall_pct, th->excellent_attend_pct, th->excellent_min_subj_pct);
    printf("    3. Good      : Not At-Risk, Overall >= %.1f%%, Attend >= %.1f%%, min subj >= %.1f%%\n",
           th->good_overall_pct, th->good_attendance_pct, th->good_min_subj_pct);
    printf("    4. Average   : All other passing students meeting attendance minimum\n");
    print_rule(stdout, '=', 78);
}

void ui_configure_thresholds(EWSSystem *sys) {
    Thresholds *th = &sys->thresholds;
    printf("\nCustomize Thresholds (press Enter-equivalent value; re-analyzes all students):\n");
    th->attendance_warn     = ui_read_double("  Attendance warning minimum %   [default 75]: ", 30.0, 99.0);
    th->attendance_critical = ui_read_double("  Attendance critical %          [default 65]: ", 10.0, th->attendance_warn);
    th->pass_marks_pct      = ui_read_double("  Subject pass marks %           [default 40]: ", 10.0, 80.0);
    th->overall_atrisk_pct  = ui_read_double("  Overall At-Risk threshold %    [default 50]: ", 20.0, 85.0);
    th->good_overall_pct    = ui_read_double("  Good category min overall %    [default 70]: ", th->overall_atrisk_pct, 95.0);
    th->excellent_overall_pct = ui_read_double("  Excellent min overall %        [default 85]: ", th->good_overall_pct, 100.0);
    th->decline_avg_drop    = ui_read_double("  Avg assessment drop warning    [default 10]: ", 2.0, 50.0);
    th->inconsistency_stddev = ui_read_double("  Subject StdDev inconsistency   [default 18]: ", 5.0, 45.0);

    ews_analyze_all(sys);
    printf("[OK] Thresholds updated and all %d student(s) re-analyzed.\n", sys->student_count);
}

void ui_configure_subjects(EWSSystem *sys) {
    printf("\nCURRENT CONFIGURATION: %d subject(s), %d assessment(s)/subject\n",
           sys->num_subjects, sys->num_assessments);
    for (int j = 0; j < sys->num_subjects; j++) {
        printf("  %d. %s (Max Marks/Assessment: %.1f)\n",
               j + 1, sys->subjects[j].name, sys->subjects[j].max_marks);
    }

    if (sys->student_count > 0) {
        if (!ui_confirm("\nChanging subjects/assessments will clear loaded students. Continue?")) {
            return;
        }
    }

    int ns = ui_read_int("Enter number of subjects (1-8): ", 1, MAX_SUBJECTS);
    int na = ui_read_int("Enter assessments per subject (1-3): ", 1, MAX_ASSESSMENTS);

    sys->num_subjects = ns;
    sys->num_assessments = na;
    sys->student_count = 0;

    for (int a = 0; a < na; a++) {
        char prompt[64];
        snprintf(prompt, sizeof(prompt), "  Name for Assessment %d (e.g., IA-%d): ", a + 1, a + 1);
        ui_read_string(prompt, sys->assess_names[a], MAX_ASSESS_NAME, false);
    }
    for (int j = 0; j < ns; j++) {
        char prompt[64];
        snprintf(prompt, sizeof(prompt), "  Name for Subject %d: ", j + 1);
        ui_read_string(prompt, sys->subjects[j].name, MAX_SUBJ_NAME, false);
        snprintf(prompt, sizeof(prompt), "  Max marks per assessment for %s: ", sys->subjects[j].name);
        sys->subjects[j].max_marks = ui_read_double(prompt, 10.0, 500.0);
    }
    printf("[OK] Subject and assessment configuration saved.\n");
}

static void read_student_marks(const EWSSystem *sys, Student *st) {
    printf("\nEnter marks for each subject:\n");
    for (int j = 0; j < sys->num_subjects; j++) {
        double max_m = sys->subjects[j].max_marks;
        for (int a = 0; a < sys->num_assessments; a++) {
            char prompt[96];
            if (sys->num_assessments > 1) {
                snprintf(prompt, sizeof(prompt), "  %-22s [%s, 0-%.0f]: ",
                         sys->subjects[j].name, sys->assess_names[a], max_m);
            } else {
                snprintf(prompt, sizeof(prompt), "  %-22s [0-%.0f]: ",
                         sys->subjects[j].name, max_m);
            }
            st->marks[j][a] = ui_read_double(prompt, 0.0, max_m);
        }
    }
}

void ui_add_student_interactive(EWSSystem *sys) {
    if (sys->student_count >= MAX_STUDENTS) {
        printf("\n[!] Maximum capacity (%d students) reached.\n", MAX_STUDENTS);
        return;
    }

    Student st;
    memset(&st, 0, sizeof(st));

    printf("\nADD NEW STUDENT\n");
    print_rule(stdout, '-', 50);
    for (;;) {
        ui_read_string("Student ID / Roll No : ", st.id, sizeof(st.id), false);
        if (ews_find_student(sys, st.id) >= 0) {
            printf("  [!] ID '%s' already exists. Enter a unique ID.\n", st.id);
            continue;
        }
        break;
    }
    ui_read_string("Full Name            : ", st.name, sizeof(st.name), false);
    ui_read_string("Department / Branch  : ", st.department, sizeof(st.department), false);
    st.semester   = ui_read_int("Semester (1-12)      : ", 1, 12);
    st.attendance = ui_read_double("Attendance % (0-100) : ", 0.0, 100.0);

    read_student_marks(sys, &st);
    ews_analyze_student(sys, &st);
    sys->students[sys->student_count++] = st;

    printf("\n[OK] Student added and analyzed successfully!");
    ui_print_student_detail(sys, &sys->students[sys->student_count - 1]);
}

void ui_edit_student_interactive(EWSSystem *sys) {
    if (sys->student_count == 0) {
        printf("\n[!] No students loaded.\n");
        return;
    }
    char id[MAX_ID_LEN];
    ui_read_string("\nEnter Student ID to edit: ", id, sizeof(id), false);
    int idx = ews_find_student(sys, id);
    if (idx < 0) {
        printf("[!] Student ID '%s' not found.\n", id);
        return;
    }

    Student *st = &sys->students[idx];
    printf("\nEditing %s (%s)\n", st->name, st->id);
    printf("  1. Update Name / Department / Semester\n");
    printf("  2. Update Attendance Percentage\n");
    printf("  3. Update Subject Marks\n");
    printf("  4. Cancel\n");
    int ch = ui_read_int("Choice: ", 1, 4);

    if (ch == 1) {
        char buf[MAX_NAME_LEN];
        ui_read_string("New Name (Enter to keep current)       : ", buf, sizeof(buf), true);
        if (buf[0] != '\0') snprintf(st->name, sizeof(st->name), "%s", buf);
        ui_read_string("New Department (Enter to keep current) : ", buf, sizeof(buf), true);
        if (buf[0] != '\0') snprintf(st->department, sizeof(st->department), "%s", buf);
        st->semester = ui_read_int("Semester (1-12): ", 1, 12);
    } else if (ch == 2) {
        st->attendance = ui_read_double("New Attendance % (0-100): ", 0.0, 100.0);
    } else if (ch == 3) {
        read_student_marks(sys, st);
    } else {
        return;
    }

    ews_analyze_student(sys, st);
    printf("\n[OK] Updated and re-analyzed!");
    ui_print_student_detail(sys, st);
}

void ui_delete_student_interactive(EWSSystem *sys) {
    if (sys->student_count == 0) {
        printf("\n[!] No students loaded.\n");
        return;
    }
    char id[MAX_ID_LEN];
    ui_read_string("\nEnter Student ID to delete: ", id, sizeof(id), false);
    int idx = ews_find_student(sys, id);
    if (idx < 0) {
        printf("[!] Student ID '%s' not found.\n", id);
        return;
    }

    printf("Found: %s (%s), Overall %.1f%%, %s\n",
           sys->students[idx].name, sys->students[idx].id,
           sys->students[idx].overall_pct,
           ews_category_name(sys->students[idx].category));
    if (!ui_confirm("Are you sure you want to delete this record?")) {
        printf("Cancelled.\n");
        return;
    }

    for (int i = idx; i < sys->student_count - 1; i++) {
        sys->students[i] = sys->students[i + 1];
    }
    sys->student_count--;
    printf("[OK] Student record deleted.\n");
}

static bool contains_case_insensitive(const char *haystack, const char *needle) {
    if (!needle || *needle == '\0') return true;
    size_t nlen = strlen(needle);
    for (const char *h = haystack; *h; h++) {
        size_t k = 0;
        while (k < nlen && h[k] &&
               tolower((unsigned char)h[k]) == tolower((unsigned char)needle[k])) {
            k++;
        }
        if (k == nlen) return true;
    }
    return false;
}

void ui_search_student_interactive(const EWSSystem *sys) {
    if (sys->student_count == 0) {
        printf("\n[!] No students loaded.\n");
        return;
    }
    char query[MAX_NAME_LEN];
    ui_read_string("\nEnter Student ID or partial Name: ", query, sizeof(query), false);

    int exact = ews_find_student(sys, query);
    if (exact >= 0) {
        ui_print_student_detail(sys, &sys->students[exact]);
        return;
    }

    int matches[MAX_STUDENTS];
    int mcount = 0;
    for (int i = 0; i < sys->student_count; i++) {
        if (contains_case_insensitive(sys->students[i].id, query) ||
            contains_case_insensitive(sys->students[i].name, query)) {
            matches[mcount++] = i;
        }
    }

    if (mcount == 0) {
        printf("[!] No matching students found for '%s'.\n", query);
        return;
    }
    if (mcount == 1) {
        ui_print_student_detail(sys, &sys->students[matches[0]]);
        return;
    }

    printf("\nMatching Students (%d):\n", mcount);
    for (int k = 0; k < mcount; k++) {
        const Student *st = &sys->students[matches[k]];
        printf("  %d. %-10s %-24s Overall: %5.1f%%  [%s]\n",
               k + 1, st->id, st->name, st->overall_pct,
               ews_category_name(st->category));
    }
    int pick = ui_read_int("Select number to view full report (0 to cancel): ", 0, mcount);
    if (pick > 0) {
        ui_print_student_detail(sys, &sys->students[matches[pick - 1]]);
    }
}

void ui_write_full_report(const EWSSystem *sys, FILE *out) {
    ClassStats stats;
    ews_compute_class_stats(sys, &stats);

    print_rule(out, '=', 94);
    fprintf(out, "      EARLY WARNING SYSTEM FOR STUDENT ACADEMIC PERFORMANCE - FULL ANALYSIS REPORT\n");
    print_rule(out, '=', 94);

    write_class_dashboard(sys, &stats, out);
    write_subject_analytics(sys, &stats, out);
    write_all_students_table(sys, out);
    write_attention_list(sys, RISK_NONE, out);
    write_recommendations_all(sys, out);
}
