#pragma once
#include <string>

class CalibrationBuilder
{
public:
    struct Config
    {
        std::string rawDir;
        std::string edgeXml;
        std::string tazTargetCsv;
        std::string pointExcludeCsv;
        std::string sectionExcludeCsv;
        std::string pointLinkMapCsv;
        std::string sectionLinkMapCsv;
        std::string state50Csv;
        
        std::string dayTarget;

        int binSize;
        int localRange;
        int minDataCount;
        int minPointCount;

        double sensitiveSpdPer100;
        double localRSquareMin;
        double freeFlowPosition;
        double saturatedPosition;

        Config()
            : binSize(50),
              localRange(100),
              minDataCount(20),
              minPointCount(3),
              sensitiveSpdPer100(0.20),
              localRSquareMin(0.50),
              freeFlowPosition(0.67),
              saturatedPosition(0.33)
        {}
    };

    explicit CalibrationBuilder(const Config& config);

    bool BuildAll();
    bool BuildPointLinkMap();
    bool BuildSectionLinkMap();
    bool BuildCalibrationState50();

private:
    Config cfg_;
};
