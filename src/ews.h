#ifndef EWS_H
#define EWS_H

#include <stdbool.h>
#include <stdio.h>

#define MAX_STUDENTS     200
#define MAX_SUBJECTS     8
#define MAX_ASSESSMENTS  3
#define MAX_NAME_LEN     64
#define MAX_ID_LEN       20
#define MAX_DEPT_LEN     32
#define MAX_SUBJ_NAME    32
#define MAX_ASSESS_NAME  20
#define MAX_REC_LEN      256
#define MAX_RECS         10
#define MAX_LINE_LEN     1024

/* Risk factor bitmask flags */
#define RISK_NONE             0u
#define RISK_LOW_ATTENDANCE   (1u << 0)
#define RISK_CRITICAL_ATTEND  (1u << 1)
#define RISK_POOR_OVERALL     (1u << 2)
#define RISK_FAILED_SUBJECT   (1u << 3)
#define RISK_WEAK_SUBJECT     (1u << 4)
#define RISK_DECLINING        (1u << 5)
#define RISK_INCONSISTENT     (1u << 6)
#define RISK_SEVERE_DROP      (1u << 7)

typedef enum {
    CAT_EXCELLENT = 0,
    CAT_GOOD      = 1,
    CAT_AVERAGE   = 2,
    CAT_AT_RISK   = 3
} Category;

typedef enum {
    SEV_NONE     = 0,
    SEV_MODERATE = 1,
    SEV_HIGH     = 2,
    SEV_CRITICAL = 3
} Severity;

typedef struct {
    char   name[MAX_SUBJ_NAME];
    double max_marks; /* Max marks per assessment for this subject */
} SubjectInfo;

typedef struct {
    double attendance_warn;       /* Default: 75.0% */
    double attendance_critical;   /* Default: 65.0% */
    double pass_marks_pct;        /* Default: 40.0% */
    double weak_marks_pct;        /* Default: 50.0% */
    double overall_atrisk_pct;    /* Default: 50.0% */
    double good_overall_pct;      /* Default: 70.0% */
    double good_attendance_pct;   /* Default: 80.0% */
    double good_min_subj_pct;     /* Default: 55.0% */
    double excellent_overall_pct; /* Default: 85.0% */
    double excellent_attend_pct;  /* Default: 85.0% */
    double excellent_min_subj_pct;/* Default: 70.0% */
    double decline_avg_drop;      /* Default: 10.0 percentage points */
    double decline_subj_drop;     /* Default: 20.0 percentage points */
    double decline_atrisk_drop;   /* Default: 15.0 pts with overall < 60% */
    double inconsistency_stddev;  /* Default: 18.0 percentage points */
} Thresholds;

typedef struct {
    /* Core student input */
    char   id[MAX_ID_LEN];
    char   name[MAX_NAME_LEN];
    char   department[MAX_DEPT_LEN];
    int    semester;
    double attendance; /* 0.0 to 100.0 */
    double marks[MAX_SUBJECTS][MAX_ASSESSMENTS];

    /* Computed subject-wise metrics */
    double subject_pct[MAX_SUBJECTS];   /* Average % across assessments */
    double subject_delta[MAX_SUBJECTS]; /* Latest % - First % */

    /* Computed overall metrics */
    double   total_obtained;
    double   total_possible;
    double   overall_pct;
    double   avg_delta;
    double   subject_stddev;
    double   gpa;                       /* 10-point scale */
    char     grade[4];
    int      strongest_idx;
    int      weakest_idx;
    int      failed_count;
    int      weak_count;

    /* Risk analysis */
    unsigned int risk_flags;
    int          risk_score;            /* 0 to 100 */
    Category     category;
    Severity     severity;

    /* Recommendations */
    char recommendations[MAX_RECS][MAX_REC_LEN];
    int  rec_count;
} Student;

typedef struct {
    double average;
    double highest;
    double lowest;
    double stddev;
    int    highest_idx;
    int    lowest_idx;
    int    pass_count;
    int    fail_count;
    int    weak_count;
    int    declining_count;
    double pass_rate;
} SubjectStats;

typedef struct {
    int          student_count;
    double       class_average;
    double       class_median;
    double       class_highest;
    double       class_lowest;
    double       class_stddev;
    double       avg_attendance;
    int          low_attendance_count;
    int          cat_counts[4]; /* Indexed by Category */
    int          sev_counts[4]; /* Indexed by Severity */
    SubjectStats subj_stats[MAX_SUBJECTS];
} ClassStats;

typedef struct {
    int         num_subjects;
    int         num_assessments;
    SubjectInfo subjects[MAX_SUBJECTS];
    char        assess_names[MAX_ASSESSMENTS][MAX_ASSESS_NAME];
    Thresholds  thresholds;
    Student     students[MAX_STUDENTS];
    int         student_count;
} EWSSystem;

/* --- analysis.c --- */
void        ews_init_defaults(EWSSystem *sys);
void        ews_analyze_student(const EWSSystem *sys, Student *st);
void        ews_analyze_all(EWSSystem *sys);
void        ews_compute_class_stats(const EWSSystem *sys, ClassStats *stats);
int         ews_find_student(const EWSSystem *sys, const char *id);
int         ews_get_attention_indices(const EWSSystem *sys, int *indices,
                                      unsigned int filter_flag);
const char *ews_category_name(Category cat);
const char *ews_severity_name(Severity sev);
void        ews_format_risk_flags(unsigned int flags, char *buf, size_t buf_size);
void        ews_trend_label(double delta, double threshold, char *buf, size_t buf_size);

/* --- storage.c --- */
bool ews_load_csv(EWSSystem *sys, const char *filepath, char *err_buf, size_t err_size);
bool ews_save_csv(const EWSSystem *sys, const char *filepath, char *err_buf, size_t err_size);
bool ews_export_report(const EWSSystem *sys, const char *filepath, char *err_buf, size_t err_size);
bool ews_export_attention_csv(const EWSSystem *sys, const char *filepath, char *err_buf, size_t err_size);

/* --- ui.c --- */
void ui_clear_screen(void);
void ui_pause(void);
int  ui_read_int(const char *prompt, int min_val, int max_val);
double ui_read_double(const char *prompt, double min_val, double max_val);
void ui_read_string(const char *prompt, char *buf, size_t buf_size, bool allow_empty);
bool ui_confirm(const char *prompt);

void ui_print_banner(void);
void ui_print_main_menu(const EWSSystem *sys);
void ui_print_all_students(const EWSSystem *sys);
void ui_print_student_detail(const EWSSystem *sys, const Student *st);
void ui_print_subject_analytics(const EWSSystem *sys, const ClassStats *stats);
void ui_print_class_dashboard(const EWSSystem *sys, const ClassStats *stats);
void ui_print_attention_list(const EWSSystem *sys, unsigned int filter_flag);
void ui_print_recommendations_all(const EWSSystem *sys);
void ui_print_thresholds(const EWSSystem *sys);
void ui_configure_subjects(EWSSystem *sys);
void ui_configure_thresholds(EWSSystem *sys);
void ui_add_student_interactive(EWSSystem *sys);
void ui_edit_student_interactive(EWSSystem *sys);
void ui_delete_student_interactive(EWSSystem *sys);
void ui_search_student_interactive(const EWSSystem *sys);
void ui_write_full_report(const EWSSystem *sys, FILE *out);

#endif /* EWS_H */
