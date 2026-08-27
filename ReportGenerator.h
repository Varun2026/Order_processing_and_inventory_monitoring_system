#ifndef REPORT_GENERATOR_H
#define REPORT_GENERATOR_H

#include <string>
#include "DatabaseDAO.h"

// Generates a CSV report of all orders placed within a given date range.
// Access to this class is gated by RBACManager (Action::GENERATE_REPORT),
// restricted to the Backend Engine Manager role.
class ReportGenerator {
public:
    explicit ReportGenerator(DatabaseDAO& dao) : dao_(dao) {}

    // fromDate/toDate expected as "YYYY-MM-DD". Writes a CSV file to outPath
    // and returns the number of orders included in the report.
    size_t generate(const std::string& fromDate, const std::string& toDate,
                     const std::string& outPath);

private:
    DatabaseDAO& dao_;
};

#endif // REPORT_GENERATOR_H
