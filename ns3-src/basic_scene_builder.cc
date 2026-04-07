#include "ns3/core-module.h"
#include "ns3/network-module.h"
#include "ns3/mobility-module.h"

#include <fstream>
#include <vector>
#include <cmath>
#include <limits>
#include <sstream>

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("BasicSceneBuilder");

static NodeContainer g_bsNodes;
static NodeContainer g_ueNodes;

static std::ofstream g_ueTraceFile;
static std::ofstream g_bsLoadFile;

static double g_logInterval = 1.0;     // seconds
static double g_simulationTime = 60.0; // seconds

// -------------------------
// 工具函式：算兩點距離
// -------------------------
double
Distance(Vector a, Vector b)
{
    double dx = a.x - b.x;
    double dy = a.y - b.y;
    double dz = a.z - b.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

// -------------------------
// 找最近基地台
// -------------------------
uint32_t
FindNearestBs(Vector uePos)
{
    double minDist = std::numeric_limits<double>::max();
    uint32_t bestBsId = 0;

    for (uint32_t i = 0; i < g_bsNodes.GetN(); ++i)
    {
        Ptr<MobilityModel> bsMob = g_bsNodes.Get(i)->GetObject<MobilityModel>();
        Vector bsPos = bsMob->GetPosition();

        double d = Distance(uePos, bsPos);
        if (d < minDist)
        {
            minDist = d;
            bestBsId = i;
        }
    }

    return bestBsId;
}

// -------------------------
// 週期性紀錄 UE 與 BS 負載
// -------------------------
void
LogState()
{
    double now = Simulator::Now().GetSeconds();

    std::vector<uint32_t> bsLoad(g_bsNodes.GetN(), 0);

    // 先記錄 UE 狀態，並統計每個基地台負載
    for (uint32_t i = 0; i < g_ueNodes.GetN(); ++i)
    {
        Ptr<MobilityModel> ueMob = g_ueNodes.Get(i)->GetObject<MobilityModel>();
        Vector uePos = ueMob->GetPosition();

        uint32_t servingBs = FindNearestBs(uePos);
        bsLoad[servingBs]++;

        g_ueTraceFile << now << ","
                      << i << ","
                      << uePos.x << ","
                      << uePos.y << ","
                      << uePos.z << ","
                      << servingBs
                      << std::endl;
    }

    // 再記錄每個基地台負載
    for (uint32_t j = 0; j < g_bsNodes.GetN(); ++j)
    {
        Ptr<MobilityModel> bsMob = g_bsNodes.Get(j)->GetObject<MobilityModel>();
        Vector bsPos = bsMob->GetPosition();

        g_bsLoadFile << now << ","
                     << j << ","
                     << bsPos.x << ","
                     << bsPos.y << ","
                     << bsPos.z << ","
                     << bsLoad[j]
                     << std::endl;
    }

    if (now + g_logInterval <= g_simulationTime)
    {
        Simulator::Schedule(Seconds(g_logInterval), &LogState);
    }
}

// -------------------------
// 建立基地台位置：1 中心 + 6 周圍
// -------------------------
void
SetupBaseStations()
{
    g_bsNodes.Create(7);

    MobilityHelper mobility;
    Ptr<ListPositionAllocator> positionAlloc = CreateObject<ListPositionAllocator>();

    // 場景：1000 x 1000
    // 中心基地台
    positionAlloc->Add(Vector(500.0, 500.0, 0.0));

    // 六個周邊基地台
    positionAlloc->Add(Vector(500.0, 800.0, 0.0));
    positionAlloc->Add(Vector(760.0, 650.0, 0.0));
    positionAlloc->Add(Vector(760.0, 350.0, 0.0));
    positionAlloc->Add(Vector(500.0, 200.0, 0.0));
    positionAlloc->Add(Vector(240.0, 350.0, 0.0));
    positionAlloc->Add(Vector(240.0, 650.0, 0.0));

    mobility.SetPositionAllocator(positionAlloc);
    mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
    mobility.Install(g_bsNodes);
}

// -------------------------
// 給 UE 設定圓形迴圈 waypoint 路徑
// -------------------------
void
SetupUeCircularMobility(uint32_t ueCount)
{
    g_ueNodes.Create(ueCount);

    MobilityHelper mobility;
    mobility.SetMobilityModel("ns3::WaypointMobilityModel");
    mobility.Install(g_ueNodes);

    // 幫每個 UE 設定不同的圓心、半徑、相位
    for (uint32_t i = 0; i < ueCount; ++i)
    {
        Ptr<WaypointMobilityModel> wp = g_ueNodes.Get(i)->GetObject<WaypointMobilityModel>();

        // 前半 UE 比較靠中心，後半 UE 較分散
        double centerX = (i < ueCount * 0.7) ? 500.0 : 300.0 + (i % 4) * 120.0;
        double centerY = (i < ueCount * 0.7) ? 500.0 : 300.0 + ((i / 4) % 4) * 120.0;

        double radius = 60.0 + (i % 5) * 20.0;
        double phase = (2.0 * M_PI / ueCount) * i;

        // 每 2 秒一個 waypoint，組成循環路徑
        double timeStep = 2.0;
        uint32_t points = static_cast<uint32_t>(g_simulationTime / timeStep) + 1;

        for (uint32_t k = 0; k < points; ++k)
        {
            double t = k * timeStep;
            double angle = phase + 2.0 * M_PI * (t / 20.0); // 20 秒繞一圈

            double x = centerX + radius * std::cos(angle);
            double y = centerY + radius * std::sin(angle);

            // 限制在場景內
            x = std::max(0.0, std::min(1000.0, x));
            y = std::max(0.0, std::min(1000.0, y));

            wp->AddWaypoint(Waypoint(Seconds(t), Vector(x, y, 0.0)));
        }
    }
}

int
main(int argc, char *argv[])
{
    uint32_t ueCount = 20;
    std::string ueTracePath = "/home/ns3/my-ns3-project/output/ue_trace.csv";
    std::string bsLoadPath = "/home/ns3/my-ns3-project/output/bs_load.csv";

    CommandLine cmd(__FILE__);
    cmd.AddValue("ueCount", "Number of UE nodes", ueCount);
    cmd.AddValue("simulationTime", "Total simulation time in seconds", g_simulationTime);
    cmd.AddValue("logInterval", "Logging interval in seconds", g_logInterval);
    cmd.AddValue("ueTracePath", "UE trace CSV output path", ueTracePath);
    cmd.AddValue("bsLoadPath", "BS load CSV output path", bsLoadPath);
    cmd.Parse(argc, argv);

    SetupBaseStations();
    SetupUeCircularMobility(ueCount);

    g_ueTraceFile.open(ueTracePath.c_str(), std::ios::out);
    g_bsLoadFile.open(bsLoadPath.c_str(), std::ios::out);

    if (!g_ueTraceFile.is_open() || !g_bsLoadFile.is_open())
    {
        NS_LOG_ERROR("Failed to open output files. Check output directory path.");
        return 1;
    }

    // CSV 標頭
    g_ueTraceFile << "time,ueId,x,y,z,servingBs" << std::endl;
    g_bsLoadFile << "time,bsId,x,y,z,load" << std::endl;

    Simulator::Schedule(Seconds(0.0), &LogState);

    Simulator::Stop(Seconds(g_simulationTime));
    Simulator::Run();
    Simulator::Destroy();

    g_ueTraceFile.close();
    g_bsLoadFile.close();

    std::cout << "Simulation completed." << std::endl;
    std::cout << "UE trace saved to: " << ueTracePath << std::endl;
    std::cout << "BS load saved to: " << bsLoadPath << std::endl;

    return 0;
}