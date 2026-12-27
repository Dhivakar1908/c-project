# Early Warning System for Student Academic Performance (Team 1)

A modular C11 console application designed to help educational institutions identify students whose academic performance is low, declining, or inconsistent **before final examinations**. It analyzes attendance, subject-wise marks, assessment trends, and cross-subject consistency to classify students, prioritize interventions, and generate actionable recommendations.

## Features

- **Student Record Management**: Add, view, search (by ID or partial name), edit, and delete student records with strict input validation.
- **Subject-Wise & Overall Performance**:
  - Calculates per-subject percentage, status (`TOP`, `OK`, `WEAK`, `FAIL`), and assessment trend (`IA-1` -> `IA-2`, up to 3 assessments per subject).
  - Computes overall total, percentage, letter grade, 10-point GPA estimate, strongest/weakest subject, and cross-subject standard deviation (consistency metric).
  - Generates class-wide subject analytics (average, highest, lowest, std dev, pass/fail count, pass rate, declining count).
- **Early Warning & Risk Detection**:
  - Detects low attendance (`< 75%`), critical attendance (`< 65%`), poor overall marks (`< 50%`), failed subjects (`< 40%`), weak subjects (`< 50%`), declining assessment trends, and inconsistent marks across subjects.
  - Computes a weighted **Risk Score (0–100)** and severity (`CRITICAL`, `HIGH`, `MODERATE`).
- **Four-Tier Student Classification**:
  - **Excellent**, **Good**, **Average**, and **At-Risk** (with configurable thresholds).
- **Priority Attention Watchlist**:
  - Automatically ranks students requiring academic attention by risk priority.
  - Supports filtering by specific risk factor (Low Attendance, Failed Subjects, Poor Overall Marks, Declining Trend, Inconsistent Marks).
- **Tailored Improvement Recommendations**:
  - Generates specific, actionable guidance per student referencing exact attendance deficits, failed/weak subjects, assessment drops, and study-time rebalancing.
- **CSV Persistence & Report Export**:
  - Load/save student datasets via self-describing CSV files (`#EWS_META` header).
  - Export formatted full analysis reports (`ews_report.txt`) and prioritized attention CSVs (`attention_list.csv`).
- **Non-Interactive CLI Mode**: Useful for batch processing and demonstrations.

## Project Structure

```text
student-ews/
├── src/
│   ├── ews.h          # Data structures, risk flags, constants & prototypes
│   ├── analysis.c     # Calculations, classification, risk scoring & recommendations
│   ├── storage.c      # CSV load/save, report & attention CSV export
│   ├── ui.c           # Safe input handling, tables, charts & interactive menus
│   └── main.c         # CLI options and main application loop
├── data/
│   └── sample_students.csv   # 15-student demo dataset covering all categories & risk types
├── CMakeLists.txt
├── build.bat
└── README.md
```

## Build Instructions

### Using GCC (Windows / Linux / macOS)

```bash
gcc -Wall -Wextra -Wpedantic -std=c11 -O2 src/main.c src/analysis.c src/storage.c src/ui.c -o student_ews -lm
```

On Windows, you can also run:

```bat
build.bat
```

### Using CMake

```bash
cmake -B build
cmake --build build
```

## Usage

### Interactive Mode (with Sample Dataset)

```bash
./student_ews --demo
```

### Interactive Mode (Empty / Custom CSV)

```bash
./student_ews
./student_ews --file path/to/students.csv
```

### Non-Interactive Batch Export

```bash
./student_ews --demo --report ews_report.txt --attention attention_list.csv
```

## Default Classification Rules

| Rule | Default Condition |
|------|-------------------|
| **At-Risk** (checked first) | Overall `< 50%`, OR Attendance `< 75%`, OR any subject `< 40%`, OR average assessment drop `>= 15` pts with overall `< 60%` |
| **Excellent** | Not At-Risk, Overall `>= 85%`, Attendance `>= 85%`, every subject `>= 70%` |
| **Good** | Not At-Risk, Overall `>= 70%`, Attendance `>= 80%`, every subject `>= 55%` |
| **Average** | Remaining students meeting pass & attendance minimums |

All thresholds can be viewed and customized inside the application (Option `14`).

## Sample Dataset Highlights (`data/sample_students.csv`)

The included 15-student dataset demonstrates every outcome:
- **Excellent**: `CS101` (Aarav Sharma), `CS102` (Priya Nair), `CS112` (Neha Gupta)
- **Good**: `CS103` (Rohan Verma), `CS104` (Ananya Iyer)
- **Average / Watchlist**: `CS105` (Karthik Reddy), `CS106` (Sneha Patel - declining), `CS114` (Kavya Pillai), `CS115` (Aditya Sen - inconsistent)
- **At-Risk**:
  - `CS107` (Vikram Rao) — Low attendance (`68.0%`) despite good marks
  - `CS108` (Meera Joshi) — Failed single subject (`Data Structures`) + inconsistent
  - `CS109` (Arjun Menon) — Critical combined risk (attendance `58.5%`, failing all subjects, declining)
  - `CS110` (Divya Krishnan) — Low attendance + sharp declining trend
  - `CS111` (Siddharth Das) — Severe assessment drop (`IA-1` -> `IA-2`) + overall `< 60%`
  - `CS113` (Rahul Kumar) — Critical attendance + failed subject + declining marks

## License

Developed as an academic team project (**Team 1**).
