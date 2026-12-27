#include "ews.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void print_cli_help(const char *prog) {
    printf("Usage: %s [options]\n", prog);
    printf("Options:\n");
    printf("  --demo              Auto-load data/sample_students.csv on startup\n");
    printf("  --file <path>       Auto-load specified CSV file on startup\n");
    printf("  --report <path>     Run non-interactive analysis and write full report to <path>\n");
    printf("  --attention <path>  Export priority attention list CSV to <path>\n");
    printf("  --help              Show this help message\n");
}

static unsigned int pick_attention_filter(void) {
    printf("\nSelect Risk Filter:\n");
    printf("  1. All Requiring Attention (At-Risk & Watchlist)\n");
    printf("  2. Low Attendance Only\n");
    printf("  3. Failed Subject(s) Only\n");
    printf("  4. Poor Overall Marks Only\n");
    printf("  5. Declining Performance Trend\n");
    printf("  6. Inconsistent Marks Across Subjects\n");
    int ch = ui_read_int("Choice: ", 1, 6);
    switch (ch) {
        case 2:  return RISK_LOW_ATTENDANCE;
        case 3:  return RISK_FAILED_SUBJECT;
        case 4:  return RISK_POOR_OVERALL;
        case 5:  return RISK_DECLINING;
        case 6:  return RISK_INCONSISTENT;
        default: return RISK_NONE;
    }
}

int main(int argc, char *argv[]) {
    EWSSystem sys;
    ews_init_defaults(&sys);

    const char *load_path      = NULL;
    const char *report_path    = NULL;
    const char *attention_path = NULL;
    bool auto_report_mode      = false;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            print_cli_help(argv[0]);
            return 0;
        } else if (strcmp(argv[i], "--demo") == 0) {
            load_path = "data/sample_students.csv";
        } else if (strcmp(argv[i], "--file") == 0 && i + 1 < argc) {
            load_path = argv[++i];
        } else if (strcmp(argv[i], "--report") == 0 && i + 1 < argc) {
            report_path = argv[++i];
            auto_report_mode = true;
        } else if (strcmp(argv[i], "--attention") == 0 && i + 1 < argc) {
            attention_path = argv[++i];
            auto_report_mode = true;
        } else {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            print_cli_help(argv[0]);
            return 1;
        }
    }

    char err_buf[256];
    if (load_path) {
        if (!ews_load_csv(&sys, load_path, err_buf, sizeof(err_buf))) {
            fprintf(stderr, "[ERROR] %s\n", err_buf);
            if (auto_report_mode) return 1;
        } else if (err_buf[0] != '\0') {
            printf("[INFO] %s\n", err_buf);
        } else {
            printf("[INFO] Loaded %d student(s) from '%s'.\n", sys.student_count, load_path);
        }
    }

    if (auto_report_mode) {
        if (report_path) {
            if (!ews_export_report(&sys, report_path, err_buf, sizeof(err_buf))) {
                fprintf(stderr, "[ERROR] %s\n", err_buf);
                return 1;
            }
            printf("[OK] Report written to '%s'.\n", report_path);
        }
        if (attention_path) {
            if (!ews_export_attention_csv(&sys, attention_path, err_buf, sizeof(err_buf))) {
                fprintf(stderr, "[ERROR] %s\n", err_buf);
                return 1;
            }
            printf("[OK] Attention list CSV written to '%s'.\n", attention_path);
        }
        return 0;
    }

    ui_print_banner();

    for (;;) {
        ui_print_main_menu(&sys);
        int choice = ui_read_int("Select an option (0-14): ", 0, 14);

        switch (choice) {
            case 1:
                ui_add_student_interactive(&sys);
                ui_pause();
                break;

            case 2:
                ui_print_all_students(&sys);
                ui_pause();
                break;

            case 3:
                ui_search_student_interactive(&sys);
                ui_pause();
                break;

            case 4:
                ui_edit_student_interactive(&sys);
                ui_pause();
                break;

            case 5:
                ui_delete_student_interactive(&sys);
                ui_pause();
                break;

            case 6: {
                ClassStats stats;
                ews_compute_class_stats(&sys, &stats);
                ui_print_class_dashboard(&sys, &stats);
                ui_pause();
                break;
            }

            case 7: {
                ClassStats stats;
                ews_compute_class_stats(&sys, &stats);
                ui_print_subject_analytics(&sys, &stats);
                ui_pause();
                break;
            }

            case 8: {
                if (sys.student_count == 0) {
                    printf("\n[!] No students loaded. Add students or load a CSV first.\n");
                } else {
                    unsigned int filter = pick_attention_filter();
                    ui_print_attention_list(&sys, filter);
                }
                ui_pause();
                break;
            }

            case 9:
                ui_print_recommendations_all(&sys);
                ui_pause();
                break;

            case 10: {
                char path[260];
                ui_read_string("\nEnter CSV path [default: data/sample_students.csv]: ",
                               path, sizeof(path), true);
                if (path[0] == '\0') {
                    snprintf(path, sizeof(path), "data/sample_students.csv");
                }
                if (ews_load_csv(&sys, path, err_buf, sizeof(err_buf))) {
                    printf("[OK] Loaded %d student(s) from '%s'.\n", sys.student_count, path);
                    if (err_buf[0] != '\0') printf("[NOTE] %s\n", err_buf);
                } else {
                    printf("[ERROR] %s\n", err_buf);
                }
                ui_pause();
                break;
            }

            case 11: {
                if (sys.student_count == 0) {
                    printf("\n[!] Nothing to save — student list is empty.\n");
                } else {
                    char path[260];
                    ui_read_string("\nEnter output CSV path [default: students_saved.csv]: ",
                                   path, sizeof(path), true);
                    if (path[0] == '\0') {
                        snprintf(path, sizeof(path), "students_saved.csv");
                    }
                    if (ews_save_csv(&sys, path, err_buf, sizeof(err_buf))) {
                        printf("[OK] Saved %d student(s) to '%s'.\n", sys.student_count, path);
                    } else {
                        printf("[ERROR] %s\n", err_buf);
                    }
                }
                ui_pause();
                break;
            }

            case 12: {
                if (sys.student_count == 0) {
                    printf("\n[!] Nothing to export — load or add students first.\n");
                } else {
                    char rpath[260], apath[260];
                    ui_read_string("\nFull report path [default: ews_report.txt]: ",
                                   rpath, sizeof(rpath), true);
                    if (rpath[0] == '\0') snprintf(rpath, sizeof(rpath), "ews_report.txt");

                    ui_read_string("Attention CSV path [default: attention_list.csv]: ",
                                   apath, sizeof(apath), true);
                    if (apath[0] == '\0') snprintf(apath, sizeof(apath), "attention_list.csv");

                    if (ews_export_report(&sys, rpath, err_buf, sizeof(err_buf))) {
                        printf("[OK] Full analysis report exported to '%s'.\n", rpath);
                    } else {
                        printf("[ERROR] %s\n", err_buf);
                    }
                    if (ews_export_attention_csv(&sys, apath, err_buf, sizeof(err_buf))) {
                        printf("[OK] Attention priority CSV exported to '%s'.\n", apath);
                    } else {
                        printf("[ERROR] %s\n", err_buf);
                    }
                }
                ui_pause();
                break;
            }

            case 13:
                ui_configure_subjects(&sys);
                ui_pause();
                break;

            case 14:
                ui_print_thresholds(&sys);
                if (ui_confirm("\nWould you like to customize thresholds?")) {
                    ui_configure_thresholds(&sys);
                }
                ui_pause();
                break;

            case 0:
                printf("\nExiting Early Warning System. Stay proactive!\n");
                return 0;
        }
    }
}
