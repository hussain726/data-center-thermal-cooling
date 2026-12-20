// ============================================================================
// Data Center Server Room Thermal Monitor
// Programming Fundamentals (PF) Semester Project
// ============================================================================

#include <iostream>
#include <iomanip>
#include <cmath>
#include <cctype>
#include <fstream>

using namespace std;

// ----------------------------------------------------------------------------
// Struct Definitions [S1-S4]
// ----------------------------------------------------------------------------

// [S2] Stores hardware workload and age details for a single server rack.
struct HardwareSpec {
    int cpuLoad;    // CPU utilization percentage (0-100)*
    int ageMonths;  // Hardware age in months (0-120)
};

// [S1, A1] Represents one physical server rack cell in the 2D room grid.
struct Rack {
    double temp;        // Current rack temperature in Celsius*
    char status;        // 'N' Normal, 'W' Warning, 'C' Critical, 'B' Broken*
    HardwareSpec specs; // Nested hardware specifications
};

// [S3] Represents a portable cooling unit that can be dispatched to racks.
struct CoolingUnit {
    char code[10];       // Unit identifier such as "CU-01"
    int row;             // Current row coordinate*
    int col;             // Current column coordinate*
    double coolingPower; // Cooling rate in Celsius per hour (default 25.0)
    bool isBusy;         // True if stationed at a rack, false if idle*
};

// [S4] Top-level system state struct holding dynamic arrays and counters.
struct DataCenter {
    Rack** grid;         // Dynamic 2D array of server racks [A1]
    double** riskGrid;   // Dynamic 2D array of thermal risk scores [A2]
    int rows;            // Number of server aisles (rows)
    int cols;            // Number of rack positions per aisle (columns)
    CoolingUnit* units;  // Dynamic 1D array of portable cooling units [S3]
    int numUnits;        // Total number of cooling units
    int currentTick;     // Elapsed simulation hours*
    int totalCooled;     // Cumulative racks cooled and recalled*
    int brokenCount;     // Total permanently burned-out racks*
    int maxBroken;       // Broken-rack limit triggering Game Over
    double peakTemp;     // Highest temperature recorded across the run*
};

// ----------------------------------------------------------------------------
// Input Validation & Status Helpers [G2, A6]
// ----------------------------------------------------------------------------

// Prompts the user for an integer within [minVal, maxVal] and validates input.
// Parameters: prompt - text shown to user; minVal/maxVal - inclusive bounds.
int getValidatedInt(const char* prompt, int minVal, int maxVal) {
    int val = 0;
    cout << prompt;
    while (!(cin >> val) || val < minVal || val > maxVal) {
        cin.clear();
        cin.ignore(1000, '\n');
        cout << "Invalid input. Enter an integer ("
            << minVal << "-" << maxVal << "): ";
    }
    return val;
}

// Prompts the user for a double within [minVal, maxVal] and validates input.
// Parameters: prompt - text shown to user; minVal/maxVal - inclusive bounds.
double getValidatedDouble(const char* prompt, double minVal, double maxVal) {
    double val = 0.0;
    cout << prompt;
    while (!(cin >> val) || val < minVal || val > maxVal) {
        cin.clear();
        cin.ignore(1000, '\n');
        cout << "Invalid input. Enter a number (" << fixed << setprecision(1)
            << minVal << "-" << maxVal << "): ";
    }
    return val;
}

// Maps a rack temperature in Celsius to its thermal status code [A6].
// Parameters: temp - current rack temperature in Celsius.
char determineStatus(double temp) {
    if (temp >= 100.0) {
        return 'B';
    }
    else if (temp >= 80.0) {
        return 'C';
    }
    else if (temp >= 65.0) {
        return 'W';
    }
    return 'N';
}

// Prints the full readable label for a rack status character.
// Parameters: status - status code ('N', 'W', 'C', or 'B').
void printStatusName(char status) {
    if (status == 'N') {
        cout << "Normal";
    }
    else if (status == 'W') {
        cout << "Warning";
    }
    else if (status == 'C') {
        cout << "Critical";
    }
    else {
        cout << "Broken";
    }
}

// Counts how many racks currently fall into each thermal status category.
// Parameters: dc - read-only state; nCount/wCount/cCount/bCount - output counts.
void countStatuses(const DataCenter* dc, int* nCount, int* wCount,
    int* cCount, int* bCount) {
    *nCount = 0;
    *wCount = 0;
    *cCount = 0;
    *bCount = 0;
    for (int i = 0; i < dc->rows; i++) {
        for (int j = 0; j < dc->cols; j++) {
            char st = dc->grid[i][j].status;
            if (st == 'N') {
                (*nCount)++;
            }
            else if (st == 'W') {
                (*wCount)++;
            }
            else if (st == 'C') {
                (*cCount)++;
            }
            else {
                (*bCount)++;
            }
        }
    }
}

// Checks whether any busy cooling unit is currently stationed at (row, col).
// Parameters: dc - read-only state; row/col - rack coordinates to check.
bool isUnitAtRack(const DataCenter* dc, int row, int col) {
    for (int i = 0; i < dc->numUnits; i++) {
        if (dc->units[i].isBusy &&
            dc->units[i].row == row &&
            dc->units[i].col == col) {
            return true;
        }
    }
    return false;
}

// Returns the grid display symbol for rack (row, col) including unit override.
// Parameters: dc - read-only state; row/col - rack coordinates.
char getRackSymbol(const DataCenter* dc, int row, int col) {
    char st = dc->grid[row][col].status;
    if (st == 'B') {
        return '+';
    }
    if (isUnitAtRack(dc, row, col)) {
        return 'U';
    }
    if (st == 'C') {
        return 'X';
    }
    else if (st == 'W') {
        return '!';
    }
    return '.';
}

// ----------------------------------------------------------------------------
// Thermal Risk & Simulation Core [M4, A2, A4, P3]
// NOTE: Functions below strictly avoid [] indexing (pointer arithmetic only).
// ----------------------------------------------------------------------------

// [A2, P3] Recomputes riskGrid using pointer arithmetic: temp + cpuLoad * 0.5.
// Parameters: dc - pointer to DataCenter state whose riskGrid is updated.
void calculateRiskGrid(DataCenter* dc) {
    for (int i = 0; i < dc->rows; i++) {
        for (int j = 0; j < dc->cols; j++) {
            double t = (*(*(dc->grid + i) + j)).temp;
            int load = (*(*(dc->grid + i) + j)).specs.cpuLoad;
            *(*(dc->riskGrid + i) + j) = t + (load * 0.5);
        }
    }
}

// [A4, P3] Counts orthogonal neighbors with status 'C' using pointer arithmetic.
// Parameters: dc - read-only state; row/col - coordinates of target rack.
int countCriticalNeighbors(const DataCenter* dc, int row, int col) {
    int count = 0;
    if (row - 1 >= 0 && (*(*(dc->grid + (row - 1)) + col)).status == 'C') {
        count++;
    }
    if (row + 1 < dc->rows && (*(*(dc->grid + (row + 1)) + col)).status == 'C') {
        count++;
    }
    if (col - 1 >= 0 && (*(*(dc->grid + row) + (col - 1))).status == 'C') {
        count++;
    }
    if (col + 1 < dc->cols && (*(*(dc->grid + row) + (col + 1))).status == 'C') {
        count++;
    }
    return count;
}

// Returns total cooling power applied at (row, col) by stationed busy units.
// Parameters: dc - read-only state; row/col - coordinates of target rack.
double getStationedCooling(const DataCenter* dc, int row, int col) {
    double totalCooling = 0.0;
    for (CoolingUnit* p = dc->units; p < dc->units + dc->numUnits; p++) {
        if (p->isBusy && p->row == row && p->col == col) {
            totalCooling += p->coolingPower;
        }
    }
    return totalCooling;
}

// Detaches any busy cooling unit stationed on a newly burned-out rack.
// Parameters: dc - state to update; row/col - coordinates of broken rack.
void detachUnitAtRack(DataCenter* dc, int row, int col) {
    for (CoolingUnit* p = dc->units; p < dc->units + dc->numUnits; p++) {
        if (p->isBusy && p->row == row && p->col == col) {
            p->isBusy = false;
            cout << "ALERT: Rack (" << row << ", " << col
                << ") burned out! Unit " << p->code << " detached.\n";
        }
    }
}

// Copies nextTemp values back to dc->grid and processes burnouts and peaks.
// Parameters: dc - state to update; nextTemp - 2D array of new temperatures.
void applyNextTemperatures(DataCenter* dc, double** nextTemp) {
    for (int i = 0; i < dc->rows; i++) {
        for (int j = 0; j < dc->cols; j++) {
            Rack* r = *(dc->grid + i) + j;
            double newT = *(*(nextTemp + i) + j);
            if (newT > dc->peakTemp) {
                dc->peakTemp = newT;
            }
            if (r->status != 'B') {
                r->temp = newT;
                if (newT >= 100.0) {
                    r->status = 'B';
                    r->specs.cpuLoad = 0;
                    dc->brokenCount++;
                    detachUnitAtRack(dc, i, j);
                }
                else {
                    r->status = determineStatus(newT);
                }
            }
        }
    }
}

// Allocates a dynamic 2D double array of size rows x cols.
// Parameters: rows/cols - dimensions of the temporary temperature matrix.
double** allocateTempGrid(int rows, int cols) {
    double** tempGrid = new double* [rows];
    for (int i = 0; i < rows; i++) {
        *(tempGrid + i) = new double[cols];
    }
    return tempGrid;
}

// Frees a dynamic 2D double array allocated by allocateTempGrid.
// Parameters: tempGrid - 2D array pointer; rows - number of rows to delete.
void freeTempGrid(double** tempGrid, int rows) {
    for (int i = 0; i < rows; i++) {
        delete[] * (tempGrid + i);
    }
    delete[] tempGrid;
}

// [M4, P3] Runs one simultaneous 1-hour thermal step using pointer arithmetic.
// Parameters: dc - pointer to DataCenter state updated for one hour.
void runSimulationStep(DataCenter* dc) {
    double** nextTemp = allocateTempGrid(dc->rows, dc->cols);
    for (int i = 0; i < dc->rows; i++) {
        for (int j = 0; j < dc->cols; j++) {
            Rack* r = *(dc->grid + i) + j;
            if (r->status == 'B') {
                *(*(nextTemp + i) + j) = r->temp;
            }
            else {
                double heat = (r->specs.cpuLoad * 0.15) +
                    (r->specs.ageMonths * 0.05);
                double rad = countCriticalNeighbors(dc, i, j) * 4.0;
                double cool = getStationedCooling(dc, i, j);
                double updated = r->temp + heat + rad - cool;
                if (updated < 20.0) {
                    updated = 20.0;
                }
                *(*(nextTemp + i) + j) = updated;
            }
        }
    }
    applyNextTemperatures(dc, nextTemp);
    freeTempGrid(nextTemp, dc->rows);
    dc->currentTick++;
    calculateRiskGrid(dc);
}

// ----------------------------------------------------------------------------
// Setup & Cleanup [M1, P6]
// ----------------------------------------------------------------------------

// Initializes the dynamic 1D array of CoolingUnit structs with codes CU-01..N.
// Parameters: dc - pointer to DataCenter whose units array is initialized.
void initCoolingUnits(DataCenter* dc) {
    const char* digits = "0123456789";
    dc->units = new CoolingUnit[dc->numUnits];
    for (int i = 0; i < dc->numUnits; i++) {
        int id = i + 1;
        dc->units[i].code[0] = 'C';
        dc->units[i].code[1] = 'U';
        dc->units[i].code[2] = '-';
        dc->units[i].code[3] = digits[id / 10];
        dc->units[i].code[4] = digits[id % 10];
        dc->units[i].code[5] = '\0';
        dc->units[i].row = 0;
        dc->units[i].col = 0;
        dc->units[i].coolingPower = 25.0;
        dc->units[i].isBusy = false;
    }
}

// Displays standard reference ranges before manual rack setup.
// Parameters: none.
void printReferenceGuide() {
    cout << "\n--- STANDARD RACK INPUT REFERENCE VALUES ---\n";
    cout << "Starting Temp (20.0 - 95.0 C):\n";
    cout << "  20.0 - 64.9 C -> [.] Normal\n";
    cout << "  65.0 - 79.9 C -> [!] Warning\n";
    cout << "  80.0 - 95.0 C -> [X] Critical (capped at 95.0 at startup)\n";
    cout << "CPU Load (0 - 100%): 10-35% Light | 40-70% Moderate | 75-100% Heavy\n";
    cout << "Hardware Age (0 - 120 mo): 0-24 New | 25-60 Moderate | 61-120 Old\n";
    cout << "--------------------------------------------\n";
}

// Prompts the user to manually enter temperature, CPU load, and age per rack.
// Parameters: dc - pointer to DataCenter whose grid racks are filled.
void fillManualRacks(DataCenter* dc) {
    printReferenceGuide();
    for (int i = 0; i < dc->rows; i++) {
        for (int j = 0; j < dc->cols; j++) {
            cout << "\n--- Rack [" << i << "][" << j << "] ---\n";
            cout << "Ref: Temp 20-64.9[.] / 65-79.9[!] / 80-95[X] | "
                << "Load 10-35/40-70/75-100% | Age 0-24/25-60/61-120m\n";
            double t = getValidatedDouble("  Temperature (20.0-95.0 C): ",
                20.0, 95.0);
            int load = getValidatedInt("  CPU Load (0-100%): ", 0, 100);
            int age = getValidatedInt("  Hardware Age (0-120 months): ", 0, 120);
            dc->grid[i][j].temp = t;
            dc->grid[i][j].specs.cpuLoad = load;
            dc->grid[i][j].specs.ageMonths = age;
            dc->grid[i][j].status = determineStatus(t);
            if (t > dc->peakTemp) {
                dc->peakTemp = t;
            }
        }
    }
}

// [M1] Configures room dimensions, cooling units, limits, and initial racks.
// Parameters: dc - pointer to uninitialized DataCenter state in main().
void setupSystem(DataCenter* dc) {
    cout << "====================================================\n";
    cout << "   DATA CENTER SERVER ROOM THERMAL MONITOR SETUP\n";
    cout << "====================================================\n";
    dc->rows = getValidatedInt("Enter number of server aisles/rows (2-15): ", 2, 15);
    dc->cols = getValidatedInt("Enter racks per aisle/columns (2-15): ", 2, 15);
    dc->numUnits = getValidatedInt("Enter number of cooling units (1-20): ", 1, 20);
    int maxCells = dc->rows * dc->cols;
    cout << "Max broken racks before shutdown (1-" << maxCells << "): ";
    dc->maxBroken = getValidatedInt("", 1, maxCells);

    dc->currentTick = 0;
    dc->totalCooled = 0;
    dc->brokenCount = 0;
    dc->peakTemp = 20.0;

    dc->grid = new Rack * [dc->rows];
    dc->riskGrid = new double* [dc->rows];
    for (int i = 0; i < dc->rows; i++) {
        dc->grid[i] = new Rack[dc->cols];
        dc->riskGrid[i] = new double[dc->cols];
    }
    initCoolingUnits(dc);
    fillManualRacks(dc);
    calculateRiskGrid(dc);
}

// [P6] Frees all dynamically allocated 2D and 1D arrays in reverse order.
// Parameters: dc - pointer to DataCenter state to clean up before exit.
void cleanupSystem(DataCenter* dc) {
    if (dc->grid != nullptr) {
        for (int i = 0; i < dc->rows; i++) {
            delete[] dc->grid[i];
        }
        delete[] dc->grid;
        dc->grid = nullptr;
    }
    if (dc->riskGrid != nullptr) {
        for (int i = 0; i < dc->rows; i++) {
            delete[] dc->riskGrid[i];
        }
        delete[] dc->riskGrid;
        dc->riskGrid = nullptr;
    }
    if (dc->units != nullptr) {
        delete[] dc->units;
        dc->units = nullptr;
    }
}

// ----------------------------------------------------------------------------
// Display & Rack Inspection [M2]
// ----------------------------------------------------------------------------

// [M2] Displays the aligned 2D server room grid, legend, and live counts.
// Parameters: dc - read-only pointer to DataCenter state.
void displayGrid(const DataCenter* dc) {
    int nCount = 0, wCount = 0, cCount = 0, bCount = 0;
    countStatuses(dc, &nCount, &wCount, &cCount, &bCount);

    cout << "\n--- SERVER ROOM GRID (Hour " << dc->currentTick << ") ---\n";
    cout << "        ";
    for (int j = 0; j < dc->cols; j++) {
        cout << setw(3) << j;
    }
    cout << "\n        ";
    for (int j = 0; j < dc->cols; j++) {
        cout << "---";
    }
    cout << "\n";
    for (int i = 0; i < dc->rows; i++) {
        cout << "Row " << setw(2) << i << " |";
        for (int j = 0; j < dc->cols; j++) {
            cout << setw(3) << getRackSymbol(dc, i, j);
        }
        cout << "\n";
    }
    cout << "Legend: [.] Normal (<65C)  [!] Warning (65-79.9C)  "
        << "[X] Critical (80-99.9C)\n";
    cout << "        [+] Broken (>=100C) [U] Cooling Unit Active\n";
    cout << fixed << setprecision(1);
    cout << "Summary: Normal=" << nCount << " | Warning=" << wCount
        << " | Critical=" << cCount << " | Broken=" << dc->brokenCount
        << "/" << dc->maxBroken << " | Peak=" << dc->peakTemp << " C\n";
}

// Prompts for coordinates and prints detailed diagnostics for one rack.
// Parameters: dc - read-only pointer to DataCenter state.
void inspectRack(const DataCenter* dc) {
    int r = getValidatedInt("Enter row index: ", 0, dc->rows - 1);
    int c = getValidatedInt("Enter column index: ", 0, dc->cols - 1);
    Rack target = dc->grid[r][c];

    cout << "\n--- RACK [" << r << "][" << c << "] DIAGNOSTICS ---\n";
    cout << fixed << setprecision(1);
    cout << "Temperature  : " << target.temp << " C\n";
    cout << "Status       : ";
    printStatusName(target.status);
    cout << " (" << target.status << ")\n";
    cout << "CPU Load     : " << target.specs.cpuLoad << "%\n";
    cout << "Hardware Age : " << target.specs.ageMonths << " months\n";
    cout << "Risk Score   : " << dc->riskGrid[r][c] << "\n";
    cout << "Cooling Unit : ";
    bool found = false;
    for (int i = 0; i < dc->numUnits; i++) {
        if (dc->units[i].isBusy && dc->units[i].row == r &&
            dc->units[i].col == c) {
            cout << dc->units[i].code << " (-"
                << dc->units[i].coolingPower << " C/hr)\n";
            found = true;
        }
    }
    if (!found) {
        cout << "None stationed\n";
    }
}

// ----------------------------------------------------------------------------
// CPU Load Editing [M3]
// ----------------------------------------------------------------------------

// Updates CPU load for a single non-broken rack chosen by the user.
// Parameters: dc - pointer to DataCenter state to modify.
void updateSingleRackLoad(DataCenter* dc) {
    int r = getValidatedInt("Enter row index: ", 0, dc->rows - 1);
    int c = getValidatedInt("Enter column index: ", 0, dc->cols - 1);
    if (dc->grid[r][c].status == 'B') {
        cout << "Rack [" << r << "][" << c
            << "] is Broken (+) and cannot be edited.\n";
        return;
    }
    int load = getValidatedInt("Enter new CPU Load (0-100%): ", 0, 100);
    dc->grid[r][c].specs.cpuLoad = load;
    cout << "Updated Rack [" << r << "][" << c << "] CPU Load to "
        << load << "%.\n";
}

// Updates CPU load for all non-broken racks in a rectangular block.
// Parameters: dc - pointer to DataCenter state to modify.
void updateBlockLoad(DataCenter* dc) {
    int r1 = getValidatedInt("Enter start row: ", 0, dc->rows - 1);
    int r2 = getValidatedInt("Enter end row: ", r1, dc->rows - 1);
    int c1 = getValidatedInt("Enter start column: ", 0, dc->cols - 1);
    int c2 = getValidatedInt("Enter end column: ", c1, dc->cols - 1);
    int load = getValidatedInt("Enter new CPU Load (0-100%): ", 0, 100);
    int updated = 0, skipped = 0;

    for (int i = r1; i <= r2; i++) {
        for (int j = c1; j <= c2; j++) {
            if (dc->grid[i][j].status == 'B') {
                skipped++;
            }
            else {
                dc->grid[i][j].specs.cpuLoad = load;
                updated++;
            }
        }
    }
    cout << "Block update complete: " << updated << " rack(s) updated, "
        << skipped << " broken rack(s) skipped.\n";
}

// [M3] Menu handler to update single or block CPU load and refresh display.
// Parameters: dc - pointer to DataCenter state to modify.
void updateCpuLoad(DataCenter* dc) {
    cout << "\nUpdate CPU Load Mode:\n";
    cout << "  1. Single Rack\n";
    cout << "  2. Rectangular Block\n";
    int mode = getValidatedInt("Choose mode (1-2): ", 1, 2);
    if (mode == 1) {
        updateSingleRackLoad(dc);
    }
    else {
        updateBlockLoad(dc);
    }
    calculateRiskGrid(dc);
    displayGrid(dc);
}

// ----------------------------------------------------------------------------
// Thermal Analysis & Search [M5, A3, A5, P5]
// ----------------------------------------------------------------------------

// [A2] Prints the formatted 2D thermal risk score matrix.
// Parameters: dc - read-only pointer to DataCenter state.
void printRiskMatrix(const DataCenter* dc) {
    cout << "\n--- THERMAL RISK MATRIX (temp + cpuLoad * 0.5) ---\n";
    cout << fixed << setprecision(1);
    cout << "        ";
    for (int j = 0; j < dc->cols; j++) {
        cout << setw(6) << j;
    }
    cout << "\n";
    for (int i = 0; i < dc->rows; i++) {
        cout << "Row " << setw(2) << i << " |";
        for (int j = 0; j < dc->cols; j++) {
            cout << setw(6) << dc->riskGrid[i][j];
        }
        cout << "\n";
    }
}

// [A3] Prints average temperature per row (aisle) and peak per column.
// Parameters: dc - read-only pointer to DataCenter state.
void printRowColStats(const DataCenter* dc) {
    cout << fixed << setprecision(1);
    cout << "\n--- AISLE (ROW) AVERAGE TEMPERATURES ---\n";
    for (int i = 0; i < dc->rows; i++) {
        double sum = 0.0;
        for (int j = 0; j < dc->cols; j++) {
            sum += dc->grid[i][j].temp;
        }
        cout << "  Aisle " << setw(2) << i << ": "
            << (sum / dc->cols) << " C\n";
    }
    cout << "\n--- COLUMN PEAK TEMPERATURES ---\n";
    for (int j = 0; j < dc->cols; j++) {
        double colMax = dc->grid[0][j].temp;
        for (int i = 1; i < dc->rows; i++) {
            if (dc->grid[i][j].temp > colMax) {
                colMax = dc->grid[i][j].temp;
            }
        }
        cout << "  Column " << setw(2) << j << ": " << colMax << " C\n";
    }
}

// [A5, P5] Searches the entire grid for the hottest rack and writes its indices.
// Parameters: dc - read-only state; outRow/outCol - output pointer coordinates.
void findHottestRack(const DataCenter* dc, int* outRow, int* outCol) {
    int bestR = 0;
    int bestC = 0;
    double bestTemp = dc->grid[0][0].temp;
    for (int i = 0; i < dc->rows; i++) {
        for (int j = 0; j < dc->cols; j++) {
            if (dc->grid[i][j].temp > bestTemp) {
                bestTemp = dc->grid[i][j].temp;
                bestR = i;
                bestC = j;
            }
        }
    }
    if (outRow != nullptr) {
        *outRow = bestR;
    }
    if (outCol != nullptr) {
        *outCol = bestC;
    }
}

// [M5] Refreshes riskGrid and prints matrix, row/col stats, and hottest rack.
// Parameters: dc - pointer to DataCenter state.
void runThermalAnalysis(DataCenter* dc) {
    calculateRiskGrid(dc);
    printRiskMatrix(dc);
    printRowColStats(dc);

    int hotR = 0, hotC = 0;
    findHottestRack(dc, &hotR, &hotC);
    cout << fixed << setprecision(1);
    cout << "\nHottest Rack Overall: [" << hotR << "][" << hotC << "] at "
        << dc->grid[hotR][hotC].temp << " C (";
    printStatusName(dc->grid[hotR][hotC].status);
    cout << ")\n";
}

// ----------------------------------------------------------------------------
// Cooling Unit Dispatch, Recall & Listing [M6, P2, P4]
// ----------------------------------------------------------------------------

// [P2] Returns pointer to hottest unattended Critical ('C') rack, or nullptr.
// Parameters: dc - read-only state; outRow/outCol - optional rack coordinates.
Rack* findHottestCriticalRack(const DataCenter* dc, int* outRow, int* outCol) {
    Rack* bestRack = nullptr;
    double bestTemp = -1.0;
    for (int i = 0; i < dc->rows; i++) {
        for (int j = 0; j < dc->cols; j++) {
            if (dc->grid[i][j].status == 'C' && !isUnitAtRack(dc, i, j)) {
                if (bestRack == nullptr || dc->grid[i][j].temp > bestTemp) {
                    bestTemp = dc->grid[i][j].temp;
                    bestRack = &dc->grid[i][j];
                    if (outRow != nullptr) {
                        *outRow = i;
                    }
                    if (outCol != nullptr) {
                        *outCol = j;
                    }
                }
            }
        }
    }
    return bestRack;
}

// [P2] Returns pointer to nearest idle CoolingUnit by Manhattan distance.
// Parameters: dc - read-only state; targetRow/targetCol - destination rack.
CoolingUnit* findNearestFreeUnit(const DataCenter* dc, int targetRow,
    int targetCol) {
    CoolingUnit* bestUnit = nullptr;
    int bestDist = 1000000;
    for (int i = 0; i < dc->numUnits; i++) {
        if (!dc->units[i].isBusy) {
            int dist = abs(dc->units[i].row - targetRow) +
                abs(dc->units[i].col - targetCol);
            if (bestUnit == nullptr || dist < bestDist) {
                bestDist = dist;
                bestUnit = &dc->units[i];
            }
        }
    }
    return bestUnit;
}

// Validates whether rack (r, c) is an unattended Warning or Critical rack.
// Parameters: dc - read-only state; r/c - target rack coordinates.
bool isValidDispatchTarget(const DataCenter* dc, int r, int c) {
    char st = dc->grid[r][c].status;
    if (st == 'N') {
        cout << "Rejected: Cannot place cooling unit on a [.] Normal rack.\n";
        return false;
    }
    if (st == 'B') {
        cout << "Rejected: Rack [" << r << "][" << c
            << "] is permanently [+] Broken.\n";
        return false;
    }
    if (isUnitAtRack(dc, r, c)) {
        cout << "Rejected: A cooling unit is already stationed at ["
            << r << "][" << c << "].\n";
        return false;
    }
    return true;
}

// [M6] Prompts for a Warning/Critical target and dispatches nearest free unit.
// Parameters: dc - pointer to DataCenter state to update.
void dispatchCoolingUnit(DataCenter* dc) {
    int recR = 0, recC = 0;
    Rack* rec = findHottestCriticalRack(dc, &recR, &recC);
    cout << fixed << setprecision(1);
    if (rec != nullptr) {
        cout << "Recommended Emergency Target: Critical rack (" << recR
            << ", " << recC << ") at " << rec->temp << " C.\n";
    }
    else {
        cout << "Note: No unattended Critical racks exist yet "
            << "(you may still dispatch to a [!] Warning rack).\n";
    }
    int targetR = getValidatedInt("Enter target row: ", 0, dc->rows - 1);
    int targetC = getValidatedInt("Enter target column: ", 0, dc->cols - 1);
    if (!isValidDispatchTarget(dc, targetR, targetC)) {
        return;
    }
    CoolingUnit* unit = findNearestFreeUnit(dc, targetR, targetC);
    if (unit == nullptr) {
        cout << "All cooling units are busy! Recall a cooled unit first.\n";
        return;
    }
    int dist = abs(unit->row - targetR) + abs(unit->col - targetC);
    unit->row = targetR;
    unit->col = targetC;
    unit->isBusy = true;
    cout << "Dispatched " << unit->code << " to rack [" << targetR << "]["
        << targetC << "] (" << dc->grid[targetR][targetC].temp
        << " C, distance=" << dist << ").\n";
    displayGrid(dc);
}

// Lists all busy cooling units (1..k) with readiness (< 80.0 C) and returns k.
// Parameters: dc - read-only pointer to DataCenter state.
int listBusyUnits(const DataCenter* dc) {
    int count = 0;
    cout << fixed << setprecision(1);
    cout << "\n--- BUSY COOLING UNITS ---\n";
    for (int i = 0; i < dc->numUnits; i++) {
        if (dc->units[i].isBusy) {
            count++;
            int r = dc->units[i].row;
            int c = dc->units[i].col;
            double t = dc->grid[r][c].temp;
            cout << "  " << count << ". " << dc->units[i].code << " at ["
                << r << "][" << c << "] (" << t << " C) ";
            if (t < 80.0) {
                cout << "[READY]\n";
            }
            else {
                cout << "[STILL CRITICAL]\n";
            }
        }
    }
    return count;
}

// Recalls every busy unit whose stationed rack has cooled below 80.0 C.
// Parameters: dc - pointer to DataCenter state to update.
void recallAllReadyUnits(DataCenter* dc) {
    int recalled = 0;
    for (int i = 0; i < dc->numUnits; i++) {
        if (dc->units[i].isBusy) {
            int r = dc->units[i].row;
            int c = dc->units[i].col;
            if (dc->grid[r][c].temp < 80.0) {
                dc->units[i].isBusy = false;
                dc->totalCooled++;
                recalled++;
                cout << "Recalled " << dc->units[i].code << " from rack ["
                    << r << "][" << c << "] (" << fixed << setprecision(1)
                    << dc->grid[r][c].temp << " C).\n";
            }
        }
    }
    if (recalled == 0) {
        cout << "No busy units are ready (all stationed racks >= 80.0 C).\n";
    }
    else {
        displayGrid(dc);
    }
}

// Returns a pointer to the targetNum-th (1-based) busy cooling unit.
// Parameters: dc - read-only state; targetNum - 1-based busy unit index.
CoolingUnit* getBusyUnitByIndex(const DataCenter* dc, int targetNum) {
    int count = 0;
    for (int i = 0; i < dc->numUnits; i++) {
        if (dc->units[i].isBusy) {
            count++;
            if (count == targetNum) {
                return &dc->units[i];
            }
        }
    }
    return nullptr;
}

// [M6] Lets user pull out cooling units once rack cools below 80.0 C.
// Parameters: dc - pointer to DataCenter state to update.
void recallCooledUnits(DataCenter* dc) {
    int busyCount = listBusyUnits(dc);
    if (busyCount == 0) {
        cout << "No cooling units are currently busy.\n";
        return;
    }
    int choice = getValidatedInt(
        "Select unit number to recall (0 = Recall all [READY]): ",
        0, busyCount);
    if (choice == 0) {
        recallAllReadyUnits(dc);
        return;
    }
    CoolingUnit* chosen = getBusyUnitByIndex(dc, choice);
    if (chosen == nullptr) {
        return;
    }
    double t = dc->grid[chosen->row][chosen->col].temp;
    if (t >= 80.0) {
        cout << "Refused: " << chosen->code << " is on a [X] Critical rack ("
            << fixed << setprecision(1) << t
            << " C). Must reach [!] Warning (< 80.0 C) first.\n";
        return;
    }
    chosen->isBusy = false;
    dc->totalCooled++;
    cout << "Recalled " << chosen->code << " from rack [" << chosen->row
        << "][" << chosen->col << "] (" << fixed << setprecision(1)
        << t << " C).\n";
    displayGrid(dc);
}

// [P4] Displays all cooling units using a moving pointer and -> operator.
// Parameters: dc - read-only pointer to DataCenter state.
void displayCoolingUnits(const DataCenter* dc) {
    cout << "\n--- COOLING UNITS STATUS ---\n";
    cout << fixed << setprecision(1);
    for (CoolingUnit* p = dc->units; p < dc->units + dc->numUnits; p++) {
        cout << left << setw(8) << p->code;
        if (p->isBusy) {
            cout << "BUSY   at [" << p->row << "][" << p->col << "]";
        }
        else {
            cout << "IDLE   (last [" << p->row << "][" << p->col << "])";
        }
        cout << " | Power: -" << p->coolingPower << " C/hr\n";
    }
    cout << right;
}

// ----------------------------------------------------------------------------
// Reporting, Simulation Loop & Menu [M4, M7, G1]
// ----------------------------------------------------------------------------

// Writes the formatted Final Operations Report summary to an output stream.
// Parameters: out - target stream; dc - read-only state; isGameOver - outcome.
void writeReportStream(ostream& out, const DataCenter* dc, bool isGameOver) {
    int nCount = 0, wCount = 0, cCount = 0, bCount = 0;
    countStatuses(dc, &nCount, &wCount, &cCount, &bCount);

    out << "====================================================\n";
    out << "       DATA CENTER FINAL OPERATIONS REPORT\n";
    out << "====================================================\n";
    out << "Outcome               : ";
    if (isGameOver) {
        out << "GAME OVER - DATA CENTER SHUTDOWN\n";
    }
    else {
        out << "Normal Exit (Operations Concluded)\n";
    }
    out << fixed << setprecision(1);
    out << "Room Dimensions       : " << dc->rows << " x " << dc->cols << "\n";
    out << "Hours Survived        : " << dc->currentTick << "\n";
    out << "Peak Temp Recorded    : " << dc->peakTemp << " C\n";
    out << "Total Racks Cooled    : " << dc->totalCooled << "\n";
    out << "Broken Racks / Limit  : " << dc->brokenCount << " / "
        << dc->maxBroken << "\n";
    out << "Final Rack Counts     : Normal=" << nCount
        << ", Warning=" << wCount << ", Critical=" << cCount
        << ", Broken=" << bCount << "\n";
    out << "====================================================\n";
}

// Writes the final ASCII server room grid to an output stream (for report file).
// Parameters: out - target file/output stream; dc - read-only DataCenter state.
void writeAsciiGridToStream(ostream& out, const DataCenter* dc) {
    out << "\nFinal Server Room Grid:\n";
    out << "        ";
    for (int j = 0; j < dc->cols; j++) {
        out << setw(3) << j;
    }
    out << "\n";
    for (int i = 0; i < dc->rows; i++) {
        out << "Row " << setw(2) << i << " |";
        for (int j = 0; j < dc->cols; j++) {
            out << setw(3) << getRackSymbol(dc, i, j);
        }
        out << "\n";
    }
    out << "Legend: . Normal | ! Warning | X Critical | + Broken | U Unit\n";
}

// [M7] Prints Final Report to console, saves to file, and verifies save.
// Parameters: dc - read-only state; isGameOver - true on shutdown, false exit.
void generateFinalReport(const DataCenter* dc, bool isGameOver) {
    cout << "\n";
    writeReportStream(cout, dc, isGameOver);

    ofstream outFile("Thermal_statsreport.txt");
    if (!outFile.is_open()) {
        cout << "Error: Could not open \"Thermal_statsreport.txt\" for writing.\n";
        return;
    }
    writeReportStream(outFile, dc, isGameOver);
    writeAsciiGridToStream(outFile, dc);
    bool writeOk = !outFile.fail();
    outFile.close();

    ifstream checkFile("Thermal_statsreport.txt");
    if (writeOk && checkFile.is_open()) {
        checkFile.close();
        cout << "Safety Check: File was successfully saved to "
             << "\"Thermal_statsreport.txt\".\n";
    }
    else {
        cout << "Error: File could not be saved to \"Thermal_statsreport.txt\".\n";
    }
}

// Advances simulation hour-by-hour until user exits to menu or Game Over hits.
// Parameters: dc - pointer to DataCenter state; returns true if Game Over.
bool runSimulationLoop(DataCenter* dc) {
    int cont = 1;
    while (cont == 1) {
        runSimulationStep(dc);
        displayGrid(dc);
        if (dc->brokenCount >= dc->maxBroken) {
            cout << "\n****************************************************\n";
            cout << "  DATA CENTER MELTDOWN OCCURED NO LONGER OPERATIONAL!\n";
            cout << "  Broken racks reached limit (" << dc->brokenCount
                << " / " << dc->maxBroken << ").\n";
            cout << "****************************************************\n";
            return true;
        }
        cont = getValidatedInt(
            "Simulate next hour? (1 = Yes, 0 = Open Menu): ", 0, 1);
    }
    return false;
}

// [G1] Prints the 9-option main operations menu.
// Parameters: none.
void printMenu() {
    cout << "\n================ OPERATIONS MENU ================\n";
    cout << "1. Display Server Room Grid\n";
    cout << "2. Inspect Specific Rack\n";
    cout << "3. Update Single Rack or Block CPU Load\n";
    cout << "4. Run Thermal Simulation (1-Hour Steps)\n";
    cout << "5. Run Thermal Analysis & Row/Col Stats\n";
    cout << "6. Dispatch Cooling Unit to Chosen Rack\n";
    cout << "7. Recall Cooling Unit (< 80.0 C)\n";
    cout << "8. View All Cooling Units Status\n";
    cout << "9. Generate Final Report & Exit\n";
    cout << "=================================================\n";
}

// Dispatches the selected menu option and signals Game Over or normal Exit.
// Parameters: dc - state; choice - 1..9; isGameOver - set true on shutdown.
bool handleMenuChoice(DataCenter* dc, int choice, bool* isGameOver) {
    if (choice == 1) {
        displayGrid(dc);
    }
    else if (choice == 2) {
        inspectRack(dc);
    }
    else if (choice == 3) {
        updateCpuLoad(dc);
    }
    else if (choice == 4) {
        if (runSimulationLoop(dc)) {
            *isGameOver = true;
            return false;
        }
    }
    else if (choice == 5) {
        runThermalAnalysis(dc);
    }
    else if (choice == 6) {
        dispatchCoolingUnit(dc);
    }
    else if (choice == 7) {
        recallCooledUnits(dc);
    }
    else if (choice == 8) {
        displayCoolingUnits(dc);
    }
    else if (choice == 9) {
        return false;
    }
    return true;
}

// Entry point: initializes DataCenter, runs operations loop, reports, cleans up.
// Parameters: none.
int main() {
    DataCenter dc;
    setupSystem(&dc);
    displayGrid(&dc);

    bool isGameOver = false;
    bool running = true;
    if (dc.brokenCount >= dc.maxBroken) {
        cout << "\nGAME OVER - DATA CENTER SHUTDOWN (initial limit reached)!\n";
        isGameOver = true;
        running = false;
    }
    while (running) {
        printMenu();
        int choice = getValidatedInt("Enter menu choice (1-9): ", 1, 9);
        running = handleMenuChoice(&dc, choice, &isGameOver);
    }

    generateFinalReport(&dc, isGameOver);
    cleanupSystem(&dc);
    return 0;
}
