#include "ews.h"

#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void add_recommendation(Student *st, const char *fmt, ...) {
    if (st->rec_count >= MAX_RECS) {
        return;
    }
    va_list args;
    va_start(args, fmt);
    vsnprintf(st->recommendations[st->rec_count], MAX_REC_LEN, fmt, args);
    va_end(args);
    st->rec_count++;
}

static int compare_doubles(const void *a, const void *b) {
    double da = *(const double *)a;
    double db = *(const double *)b;
    if (da < db) return -1;
    if (da > db) return 1;
    return 0;
}

static int case_insensitive_cmp(const char *a, const char *b) {
    while (*a && *b) {
        int ca = tolower((unsigned char)*a);
        int cb = tolower((unsigned char)*b);
        if (ca != cb) return ca - cb;
        a++;
        b++;
    }
    return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}

void ews_init_defaults(EWSSystem *sys) {
    memset(sys, 0, sizeof(*sys));

    sys->num_subjects = 5;
    sys->num_assessments = 2;

    const char *default_subjects[5] = {
        "Mathematics",
        "Data Structures",
        "Operating Systems",
        "Database Systems",
        "Computer Networks"
    };
    for (int j = 0; j < sys->num_subjects; j++) {
        snprintf(sys->subjects[j].name, MAX_SUBJ_NAME, "%s", default_subjects[j]);
        sys->subjects[j].max_marks = 100.0;
    }

    snprintf(sys->assess_names[0], MAX_ASSESS_NAME, "IA-1");
    snprintf(sys->assess_names[1], MAX_ASSESS_NAME, "IA-2");
    snprintf(sys->assess_names[2], MAX_ASSESS_NAME, "Model");

    sys->thresholds.attendance_warn        = 75.0;
    sys->thresholds.attendance_critical    = 65.0;
    sys->thresholds.pass_marks_pct         = 40.0;
    sys->thresholds.weak_marks_pct         = 50.0;
    sys->thresholds.overall_atrisk_pct     = 50.0;
    sys->thresholds.good_overall_pct       = 70.0;
    sys->thresholds.good_attendance_pct    = 80.0;
    sys->thresholds.good_min_subj_pct      = 55.0;
    sys->thresholds.excellent_overall_pct  = 85.0;
    sys->thresholds.excellent_attend_pct   = 85.0;
    sys->thresholds.excellent_min_subj_pct = 70.0;
    sys->thresholds.decline_avg_drop       = 10.0;
    sys->thresholds.decline_subj_drop      = 20.0;
    sys->thresholds.decline_atrisk_drop    = 15.0;
    sys->thresholds.inconsistency_stddev   = 18.0;
}

const char *ews_category_name(Category cat) {
    switch (cat) {
        case CAT_EXCELLENT: return "Excellent";
        case CAT_GOOD:      return "Good";
        case CAT_AVERAGE:   return "Average";
        case CAT_AT_RISK:   return "At-Risk";
        default:            return "Unknown";
    }
}

const char *ews_severity_name(Severity sev) {
    switch (sev) {
        case SEV_NONE:     return "None";
        case SEV_MODERATE: return "MODERATE";
        case SEV_HIGH:     return "HIGH";
        case SEV_CRITICAL: return "CRITICAL";
        default:           return "Unknown";
    }
}

void ews_format_risk_flags(unsigned int flags, char *buf, size_t buf_size) {
    if (buf_size == 0) return;
    buf[0] = '\0';

    if (flags == RISK_NONE) {
        snprintf(buf, buf_size, "None");
        return;
    }

    const struct {
        unsigned int bit;
        const char  *label;
    } items[] = {
        { RISK_CRITICAL_ATTEND, "Crit-Attend" },
        { RISK_LOW_ATTENDANCE,  "Low-Attend"  },
        { RISK_POOR_OVERALL,    "Poor-Marks"  },
        { RISK_FAILED_SUBJECT,  "Failed-Subj" },
        { RISK_WEAK_SUBJECT,    "Weak-Subj"   },
        { RISK_SEVERE_DROP,     "Severe-Drop" },
        { RISK_DECLINING,       "Declining"   },
        { RISK_INCONSISTENT,    "Inconsistent"}
    };

    size_t n = sizeof(items) / sizeof(items[0]);
    for (size_t i = 0; i < n; i++) {
        if ((flags & items[i].bit) == 0) continue;
        /* Avoid repeating Low-Attend when Crit-Attend is already shown */
        if (items[i].bit == RISK_LOW_ATTENDANCE && (flags & RISK_CRITICAL_ATTEND)) {
            continue;
        }
        /* Avoid repeating Declining when Severe-Drop is already shown */
        if (items[i].bit == RISK_DECLINING && (flags & RISK_SEVERE_DROP)) {
            continue;
        }
        size_t len = strlen(buf);
        if (len > 0 && len + 2 < buf_size) {
            strncat(buf, ", ", buf_size - len - 1);
            len = strlen(buf);
        }
        if (len < buf_size - 1) {
            strncat(buf, items[i].label, buf_size - len - 1);
        }
    }
}

void ews_trend_label(double delta, double threshold, char *buf, size_t buf_size) {
    if (delta <= -threshold) {
        snprintf(buf, buf_size, "Declining (%.1f)", delta);
    } else if (delta >= threshold) {
        snprintf(buf, buf_size, "Improving (+%.1f)", delta);
    } else {
        snprintf(buf, buf_size, "Stable (%+.1f)", delta);
    }
}

static void assign_grade_and_gpa(Student *st) {
    double p = st->overall_pct;
    if (st->failed_count > 0) {
        snprintf(st->grade, sizeof(st->grade), "F");
        st->gpa = 0.0;
        return;
    }
    if (p >= 90.0) {
        snprintf(st->grade, sizeof(st->grade), "O");
        st->gpa = 10.0;
    } else if (p >= 80.0) {
        snprintf(st->grade, sizeof(st->grade), "A+");
        st->gpa = 9.0;
    } else if (p >= 70.0) {
        snprintf(st->grade, sizeof(st->grade), "A");
        st->gpa = 8.0;
    } else if (p >= 60.0) {
        snprintf(st->grade, sizeof(st->grade), "B+");
        st->gpa = 7.0;
    } else if (p >= 50.0) {
        snprintf(st->grade, sizeof(st->grade), "B");
        st->gpa = 6.0;
    } else if (p >= 40.0) {
        snprintf(st->grade, sizeof(st->grade), "C");
        st->gpa = 5.0;
    } else {
        snprintf(st->grade, sizeof(st->grade), "F");
        st->gpa = 0.0;
    }
}

static void generate_recommendations(const EWSSystem *sys, Student *st) {
    const Thresholds *th = &sys->thresholds;
    st->rec_count = 0;

    /* 1. Attendance recommendations */
    if (st->risk_flags & RISK_CRITICAL_ATTEND) {
        double deficit = th->attendance_warn - st->attendance;
        add_recommendation(st,
            "URGENT Attendance (%.1f%%, %.1f%% below %.1f%% min): Issue formal warning, "
            "conduct immediate advisor & parent meeting, verify medical/personal leave.",
            st->attendance, deficit, th->attendance_warn);
    } else if (st->risk_flags & RISK_LOW_ATTENDANCE) {
        double deficit = th->attendance_warn - st->attendance;
        add_recommendation(st,
            "Attendance Alert (%.1f%%, %.1f%% below %.1f%% min): Commit to full attendance "
            "for upcoming lectures and check in weekly with the class advisor.",
            st->attendance, deficit, th->attendance_warn);
    }

    /* 2. Failed subjects listed explicitly */
    if (st->failed_count > 0) {
        char failed_list[180] = "";
        for (int j = 0; j < sys->num_subjects; j++) {
            if (st->subject_pct[j] < th->pass_marks_pct) {
                char entry[64];
                snprintf(entry, sizeof(entry), "%s (%.1f%%)",
                         sys->subjects[j].name, st->subject_pct[j]);
                if (failed_list[0] != '\0') {
                    strncat(failed_list, ", ", sizeof(failed_list) - strlen(failed_list) - 1);
                }
                strncat(failed_list, entry, sizeof(failed_list) - strlen(failed_list) - 1);
            }
        }
        add_recommendation(st,
            "Remedial Action (%d failed): Enroll in extra coaching and guided practice for: %s.",
            st->failed_count, failed_list);
    } else if (st->weak_count > 0) {
        char weak_list[180] = "";
        for (int j = 0; j < sys->num_subjects; j++) {
            if (st->subject_pct[j] < th->weak_marks_pct) {
                char entry[64];
                snprintf(entry, sizeof(entry), "%s (%.1f%%)",
                         sys->subjects[j].name, st->subject_pct[j]);
                if (weak_list[0] != '\0') {
                    strncat(weak_list, ", ", sizeof(weak_list) - strlen(weak_list) - 1);
                }
                strncat(weak_list, entry, sizeof(weak_list) - strlen(weak_list) - 1);
            }
        }
        add_recommendation(st,
            "Subject Reinforcement: Revise core fundamentals and solve past papers in: %s.",
            weak_list);
    }

    /* 3. Overall low score */
    if (st->risk_flags & RISK_POOR_OVERALL) {
        add_recommendation(st,
            "Structured Study Plan: Overall score (%.1f%%) is below %.1f%%. "
            "Schedule a bi-weekly faculty mentoring plan with measurable targets.",
            st->overall_pct, th->overall_atrisk_pct);
    }

    /* 4. Declining trend across assessments */
    if (sys->num_assessments > 1 && (st->risk_flags & (RISK_DECLINING | RISK_SEVERE_DROP))) {
        int worst_drop_idx = 0;
        for (int j = 1; j < sys->num_subjects; j++) {
            if (st->subject_delta[j] < st->subject_delta[worst_drop_idx]) {
                worst_drop_idx = j;
            }
        }
        if (st->avg_delta <= -th->decline_avg_drop) {
            add_recommendation(st,
                "Declining Trend (%+.1f avg pts from %s to %s): Review recent study habits; "
                "sharpest drop in %s (%+.1f pts). Intervene before final exams.",
                st->avg_delta,
                sys->assess_names[0],
                sys->assess_names[sys->num_assessments - 1],
                sys->subjects[worst_drop_idx].name,
                st->subject_delta[worst_drop_idx]);
        } else {
            add_recommendation(st,
                "Single-Subject Drop: %s fell by %.1f pts (%s to %s). "
                "Hold a focused doubt-clearing session with the subject instructor.",
                sys->subjects[worst_drop_idx].name,
                -st->subject_delta[worst_drop_idx],
                sys->assess_names[0],
                sys->assess_names[sys->num_assessments - 1]);
        }
    }

    /* 5. Inconsistent performance across subjects */
    if (st->risk_flags & RISK_INCONSISTENT) {
        add_recommendation(st,
            "Rebalance Study Time (StdDev %.1f): Strong in %s (%.1f%%) but weak in %s (%.1f%%). "
            "Shift extra weekly hours toward weaker subjects; consider peer tutoring.",
            st->subject_stddev,
            sys->subjects[st->strongest_idx].name, st->subject_pct[st->strongest_idx],
            sys->subjects[st->weakest_idx].name, st->subject_pct[st->weakest_idx]);
    }

    /* 6. Positive / category-specific guidance when not overloaded with alerts */
    if (st->category == CAT_EXCELLENT) {
        add_recommendation(st,
            "Maintain Excellence (%.1f%%, Attend %.1f%%): Encourage honors projects, "
            "research seminars, or serving as a peer mentor for At-Risk classmates.",
            st->overall_pct, st->attendance);
        if (sys->num_assessments > 1 && st->avg_delta < -3.0) {
            add_recommendation(st,
                "Early Check: Minor dip (%+.1f avg pts) detected. Keep exam readiness steady.",
                st->avg_delta);
        }
    } else if (st->category == CAT_GOOD) {
        add_recommendation(st,
            "Target Excellent Tier: Currently %.1f%% overall. Focused revision in %s (%.1f%%) "
            "can lift performance past %.0f%%.",
            st->overall_pct,
            sys->subjects[st->weakest_idx].name,
            st->subject_pct[st->weakest_idx],
            th->excellent_overall_pct);
    } else if (st->category == CAT_AVERAGE && st->rec_count == 0) {
        add_recommendation(st,
            "Steady Improvement Needed: Practice mock tests weekly, prioritize %s (%.1f%%), "
            "and aim for 70%+ overall and 80%+ attendance.",
            sys->subjects[st->weakest_idx].name,
            st->subject_pct[st->weakest_idx]);
    } else if (st->category == CAT_AT_RISK && st->rec_count == 0) {
        add_recommendation(st,
            "Academic Attention Required: Schedule an immediate counseling review with the mentor.");
    }

    /* Ensure at least one actionable line for Average students with minor flags */
    if (st->category == CAT_AVERAGE && st->rec_count < 2) {
        add_recommendation(st,
            "Consistent Preparation: Focus on %s (%.1f%%) to build a wider safety margin above pass marks.",
            sys->subjects[st->weakest_idx].name,
            st->subject_pct[st->weakest_idx]);
    }
}

void ews_analyze_student(const EWSSystem *sys, Student *st) {
    const Thresholds *th = &sys->thresholds;
    int m = sys->num_subjects;
    int k = sys->num_assessments;

    if (m <= 0 || k <= 0) return;

    st->total_obtained = 0.0;
    st->total_possible = 0.0;
    st->failed_count   = 0;
    st->weak_count     = 0;
    st->strongest_idx  = 0;
    st->weakest_idx    = 0;
    st->risk_flags     = RISK_NONE;
    st->risk_score     = 0;

    double sum_pct   = 0.0;
    double sum_delta = 0.0;
    double min_subj  = 101.0;
    double worst_subj_drop = 0.0;

    for (int j = 0; j < m; j++) {
        double max_m = sys->subjects[j].max_marks;
        if (max_m <= 0.0) max_m = 100.0;

        double subj_sum = 0.0;
        for (int a = 0; a < k; a++) {
            subj_sum += st->marks[j][a];
        }
        double total_max_j = max_m * (double)k;
        double pct = (subj_sum / total_max_j) * 100.0;

        st->subject_pct[j] = pct;
        st->total_obtained += subj_sum;
        st->total_possible += total_max_j;
        sum_pct += pct;

        if (k > 1) {
            double first_pct = (st->marks[j][0] / max_m) * 100.0;
            double last_pct  = (st->marks[j][k - 1] / max_m) * 100.0;
            st->subject_delta[j] = last_pct - first_pct;
            sum_delta += st->subject_delta[j];
            if (st->subject_delta[j] < worst_subj_drop) {
                worst_subj_drop = st->subject_delta[j];
            }
        } else {
            st->subject_delta[j] = 0.0;
        }

        if (pct > st->subject_pct[st->strongest_idx]) st->strongest_idx = j;
        if (pct < st->subject_pct[st->weakest_idx])   st->weakest_idx   = j;
        if (pct < min_subj) min_subj = pct;

        if (pct < th->pass_marks_pct) {
            st->failed_count++;
        } else if (pct < th->weak_marks_pct) {
            st->weak_count++;
        }
    }

    st->overall_pct = (st->total_possible > 0.0)
        ? (st->total_obtained / st->total_possible) * 100.0
        : 0.0;
    st->avg_delta = (k > 1) ? (sum_delta / (double)m) : 0.0;

    /* Standard deviation of subject percentages (consistency measure) */
    double mean_subj = sum_pct / (double)m;
    double var_sum = 0.0;
    for (int j = 0; j < m; j++) {
        double diff = st->subject_pct[j] - mean_subj;
        var_sum += diff * diff;
    }
    st->subject_stddev = sqrt(var_sum / (double)m);

    assign_grade_and_gpa(st);

    /* Risk flag detection & additive risk score (0..100) */
    int score = 0;

    if (st->attendance < th->attendance_critical) {
        st->risk_flags |= RISK_CRITICAL_ATTEND | RISK_LOW_ATTENDANCE;
        score += 35;
    } else if (st->attendance < th->attendance_warn) {
        st->risk_flags |= RISK_LOW_ATTENDANCE;
        score += 20;
    }

    if (st->overall_pct < th->overall_atrisk_pct) {
        st->risk_flags |= RISK_POOR_OVERALL;
        score += (st->overall_pct < 40.0) ? 35 : 22;
    }

    if (st->failed_count > 0) {
        st->risk_flags |= RISK_FAILED_SUBJECT;
        int fail_pts = st->failed_count * 15;
        if (fail_pts > 35) fail_pts = 35;
        score += fail_pts;
    } else if (st->weak_count > 0) {
        st->risk_flags |= RISK_WEAK_SUBJECT;
        score += 6;
    }

    if (k > 1) {
        if (st->avg_delta <= -th->decline_atrisk_drop) {
            st->risk_flags |= RISK_SEVERE_DROP | RISK_DECLINING;
            score += 18;
        } else if (st->avg_delta <= -th->decline_avg_drop ||
                   worst_subj_drop <= -th->decline_subj_drop) {
            st->risk_flags |= RISK_DECLINING;
            score += 10;
        }
    }

    if (st->subject_stddev >= th->inconsistency_stddev) {
        st->risk_flags |= RISK_INCONSISTENT;
        score += 8;
    }

    if (score > 100) score = 100;
    st->risk_score = score;

    /* Category classification (At-Risk checked first for early warning priority) */
    bool severe_decline_risk = (k > 1) &&
        (st->avg_delta <= -th->decline_atrisk_drop) &&
        (st->overall_pct < 60.0);

    if (st->overall_pct < th->overall_atrisk_pct ||
        st->attendance < th->attendance_warn ||
        st->failed_count > 0 ||
        severe_decline_risk) {
        st->category = CAT_AT_RISK;
    } else if (st->overall_pct >= th->excellent_overall_pct &&
               st->attendance >= th->excellent_attend_pct &&
               min_subj >= th->excellent_min_subj_pct) {
        st->category = CAT_EXCELLENT;
    } else if (st->overall_pct >= th->good_overall_pct &&
               st->attendance >= th->good_attendance_pct &&
               min_subj >= th->good_min_subj_pct) {
        st->category = CAT_GOOD;
    } else {
        st->category = CAT_AVERAGE;
    }

    /* Severity assignment */
    if (st->category == CAT_AT_RISK) {
        if (st->risk_score >= 60 ||
            ((st->risk_flags & RISK_CRITICAL_ATTEND) && (st->failed_count > 0 || st->overall_pct < 45.0))) {
            st->severity = SEV_CRITICAL;
        } else if (st->risk_score >= 35 || st->failed_count >= 2) {
            st->severity = SEV_HIGH;
        } else {
            st->severity = SEV_MODERATE;
        }
    } else if ((st->risk_flags & (RISK_DECLINING | RISK_INCONSISTENT | RISK_WEAK_SUBJECT)) &&
               st->category == CAT_AVERAGE) {
        st->severity = SEV_MODERATE;
    } else {
        st->severity = SEV_NONE;
    }

    generate_recommendations(sys, st);
}

void ews_analyze_all(EWSSystem *sys) {
    for (int i = 0; i < sys->student_count; i++) {
        ews_analyze_student(sys, &sys->students[i]);
    }
}

void ews_compute_class_stats(const EWSSystem *sys, ClassStats *stats) {
    memset(stats, 0, sizeof(*stats));
    stats->student_count = sys->student_count;
    if (sys->student_count == 0) return;

    int n = sys->student_count;
    int m = sys->num_subjects;
    const Thresholds *th = &sys->thresholds;

    double overall_vals[MAX_STUDENTS];
    double sum_overall = 0.0;
    double sum_att     = 0.0;
    stats->class_highest = sys->students[0].overall_pct;
    stats->class_lowest  = sys->students[0].overall_pct;

    for (int i = 0; i < n; i++) {
        const Student *st = &sys->students[i];
        overall_vals[i] = st->overall_pct;
        sum_overall += st->overall_pct;
        sum_att     += st->attendance;

        if (st->overall_pct > stats->class_highest) stats->class_highest = st->overall_pct;
        if (st->overall_pct < stats->class_lowest)  stats->class_lowest  = st->overall_pct;
        if (st->attendance < th->attendance_warn)   stats->low_attendance_count++;

        stats->cat_counts[st->category]++;
        stats->sev_counts[st->severity]++;
    }

    stats->class_average  = sum_overall / (double)n;
    stats->avg_attendance = sum_att / (double)n;

    qsort(overall_vals, (size_t)n, sizeof(double), compare_doubles);
    if (n % 2 == 1) {
        stats->class_median = overall_vals[n / 2];
    } else {
        stats->class_median = (overall_vals[n / 2 - 1] + overall_vals[n / 2]) / 2.0;
    }

    double var_sum = 0.0;
    for (int i = 0; i < n; i++) {
        double diff = sys->students[i].overall_pct - stats->class_average;
        var_sum += diff * diff;
    }
    stats->class_stddev = sqrt(var_sum / (double)n);

    /* Per-subject statistics */
    for (int j = 0; j < m; j++) {
        SubjectStats *ss = &stats->subj_stats[j];
        double ssum = 0.0;
        ss->highest     = sys->students[0].subject_pct[j];
        ss->lowest      = sys->students[0].subject_pct[j];
        ss->highest_idx = 0;
        ss->lowest_idx  = 0;

        for (int i = 0; i < n; i++) {
            double v = sys->students[i].subject_pct[j];
            ssum += v;
            if (v > ss->highest) {
                ss->highest = v;
                ss->highest_idx = i;
            }
            if (v < ss->lowest) {
                ss->lowest = v;
                ss->lowest_idx = i;
            }
            if (v < th->pass_marks_pct) {
                ss->fail_count++;
            } else {
                ss->pass_count++;
                if (v < th->weak_marks_pct) {
                    ss->weak_count++;
                }
            }
            if (sys->num_assessments > 1 &&
                sys->students[i].subject_delta[j] <= -th->decline_avg_drop) {
                ss->declining_count++;
            }
        }

        ss->average = ssum / (double)n;
        double svar = 0.0;
        for (int i = 0; i < n; i++) {
            double diff = sys->students[i].subject_pct[j] - ss->average;
            svar += diff * diff;
        }
        ss->stddev    = sqrt(svar / (double)n);
        ss->pass_rate = ((double)ss->pass_count / (double)n) * 100.0;
    }
}

int ews_find_student(const EWSSystem *sys, const char *id) {
    for (int i = 0; i < sys->student_count; i++) {
        if (case_insensitive_cmp(sys->students[i].id, id) == 0) {
            return i;
        }
    }
    return -1;
}

static const EWSSystem *g_sort_sys = NULL;

static int compare_attention_idx(const void *a, const void *b) {
    int ia = *(const int *)a;
    int ib = *(const int *)b;
    const Student *sa = &g_sort_sys->students[ia];
    const Student *sb = &g_sort_sys->students[ib];

    /* At-Risk students always precede non-At-Risk watchlist students */
    if (sa->category == CAT_AT_RISK && sb->category != CAT_AT_RISK) return -1;
    if (sa->category != CAT_AT_RISK && sb->category == CAT_AT_RISK) return 1;

    /* Higher risk score first */
    if (sa->risk_score != sb->risk_score) return sb->risk_score - sa->risk_score;

    /* Lower overall percentage first on tie */
    if (sa->overall_pct < sb->overall_pct) return -1;
    if (sa->overall_pct > sb->overall_pct) return 1;

    /* Lower attendance first */
    if (sa->attendance < sb->attendance) return -1;
    if (sa->attendance > sb->attendance) return 1;

    return 0;
}

int ews_get_attention_indices(const EWSSystem *sys, int *indices, unsigned int filter_flag) {
    int count = 0;
    for (int i = 0; i < sys->student_count; i++) {
        const Student *st = &sys->students[i];
        bool include = false;

        if (filter_flag == RISK_NONE) {
            /* Default attention list: all At-Risk + Average students with active warnings */
            include = (st->category == CAT_AT_RISK) ||
                      (st->severity != SEV_NONE);
        } else {
            include = (st->risk_flags & filter_flag) != 0;
        }

        if (include) {
            indices[count++] = i;
        }
    }

    if (count > 1) {
        g_sort_sys = sys;
        qsort(indices, (size_t)count, sizeof(int), compare_attention_idx);
        g_sort_sys = NULL;
    }
    return count;
}
