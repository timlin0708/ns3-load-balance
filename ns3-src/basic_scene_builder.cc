#include "ns3/applications-module.h"
#include "ns3/core-module.h"
#include "ns3/internet-module.h"
#include "ns3/lte-module.h"
#include "ns3/mobility-module.h"
#include "ns3/network-module.h"
#include "ns3/point-to-point-helper.h"

#include <cmath>
#include <fstream>
#include <map>
#include <sstream>
#include <vector>

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("LteHandoverScene");

static NodeContainer g_enbNodes;
static NodeContainer g_ueNodes;
static NetDeviceContainer g_enbDevs;
static NetDeviceContainer g_ueDevs;

static std::ofstream g_ueTraceFile;
static std::ofstream g_bsLoadFile;

static double g_logInterval = 1.0;
static double g_simulationTime = 120.0;

// cellId -> bsIndex
static std::map<uint16_t, uint32_t> g_cellIdToBsIndex;

static std::map<uint16_t, double> g_rsrpMap;
static std::map<uint16_t, double> g_sinrMap;

void
NotifyHandoverStartEnb(std::string context,uint64_t imsi,uint16_t cellId,uint16_t rnti,uint16_t targetCellId){
    std::cout << Simulator::Now().GetSeconds()
              << "s ENB handover start: IMSI=" << imsi
              << " fromCell=" << cellId
              << " toCell=" << targetCellId
              << std::endl;
}

void
NotifyHandoverEndOkEnb(std::string context,uint64_t imsi,uint16_t cellId,uint16_t rnti){
    std::cout << Simulator::Now().GetSeconds()
              << "s ENB handover end OK: IMSI=" << imsi
              << " newCell=" << cellId
              << std::endl;
}

void
NotifyConnectionEstablishedUe(std::string context,uint64_t imsi,uint16_t cellId,uint16_t rnti){
    std::cout << Simulator::Now().GetSeconds()
              << "s UE connected: IMSI=" << imsi
              << " cellId=" << cellId
              << std::endl;
}

void
SetupBaseStations(){
    g_enbNodes.Create(2);

    MobilityHelper mobility;
    Ptr<ListPositionAllocator> positionAlloc = CreateObject<ListPositionAllocator>();

    positionAlloc->Add(Vector(0, 500, 0.0));
 


    mobility.SetPositionAllocator(positionAlloc);
    mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
    mobility.Install(g_enbNodes);
}

void
SetupUeStaticMobility(uint32_t ueCount){
    g_ueNodes.Create(ueCount);

    MobilityHelper mobility;
    Ptr<ListPositionAllocator> positionAlloc = CreateObject<ListPositionAllocator>();

    for (uint32_t i = 0; i < ueCount; ++i)
    {
        positionAlloc->Add(Vector(0.0, 500.0, 0.0));
    }

    mobility.SetPositionAllocator(positionAlloc);
    mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
    mobility.Install(g_ueNodes);
}

void
SetupUeMoveRight(uint32_t ueCount){
    g_ueNodes.Create(ueCount);

    MobilityHelper mobility;
    mobility.SetMobilityModel("ns3::WaypointMobilityModel");
    mobility.Install(g_ueNodes);

    double startX = 0;
    double startY = 500.0;
    double speed = 10.0;  // m/s
    double duration = g_simulationTime;

    for (uint32_t i = 0; i < ueCount; ++i)
    {
        Ptr<WaypointMobilityModel> wp =
            g_ueNodes.Get(i)->GetObject<WaypointMobilityModel>();

        // 所有 UE 同一點出發
        double x0 = startX;
        double y0 = startY;

        // 終點：向右移動
        double x1 = startX + speed * duration;
        double y1 = y0;

        wp->AddWaypoint(Waypoint(Seconds(0.0), Vector(x0, y0, 0.0)));
        wp->AddWaypoint(Waypoint(Seconds(duration), Vector(x1, y1, 0.0)));
    }
}

void
LogState(){
    double now = Simulator::Now().GetSeconds();
    std::vector<uint32_t> bsLoad(g_enbDevs.GetN(), 0);

    for (uint32_t i = 0; i < g_ueDevs.GetN(); ++i)
    {
        Ptr<NetDevice> dev = g_ueDevs.Get(i);
        Ptr<LteUeNetDevice> ueDev = dev->GetObject<LteUeNetDevice>();
        Ptr<LteUeRrc> ueRrc = ueDev->GetRrc();

        Ptr<MobilityModel> ueMob = g_ueNodes.Get(i)->GetObject<MobilityModel>();
        Vector uePos = ueMob->GetPosition();

        uint16_t servingCellId = ueRrc->GetCellId();
        int32_t servingBsIndex = -1;

        double txPower = -999.0;

        Ptr<LteUePhy> uePhy = ueDev->GetPhy();
        DoubleValue txPowerValue;
        uePhy->GetAttribute("TxPower", txPowerValue);
        txPower = txPowerValue.Get();

        uint16_t rnti = ueRrc->GetRnti();

        double rsrp = -999.0;
        double sinr = -999.0;

        if (g_rsrpMap.find(rnti) != g_rsrpMap.end())
        {
            rsrp = g_rsrpMap[rnti];
        }

        if (g_sinrMap.find(rnti) != g_sinrMap.end())
        {
            sinr = g_sinrMap[rnti];
        }

        auto it = g_cellIdToBsIndex.find(servingCellId);
        if (it != g_cellIdToBsIndex.end())
        {
            servingBsIndex = static_cast<int32_t>(it->second);
            bsLoad[it->second]++;
        }

        g_ueTraceFile << now << ","
                    << i << ","
                    << uePos.x << ","
                    << uePos.y << ","
                    << uePos.z << ","
                    << servingCellId << ","
                    << servingBsIndex << ","
                    << rsrp << ","
                    << sinr << ","
                    << txPower
                    << std::endl;
    }

    for (uint32_t j = 0; j < g_enbDevs.GetN(); ++j)
    {
        Ptr<LteEnbNetDevice> enbDev = g_enbDevs.Get(j)->GetObject<LteEnbNetDevice>();
        uint16_t cellId = enbDev->GetCellId();

        Ptr<MobilityModel> bsMob = g_enbNodes.Get(j)->GetObject<MobilityModel>();
        Vector bsPos = bsMob->GetPosition();

        g_bsLoadFile << now << ","
                     << j << ","
                     << cellId << ","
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

void
ReportUeRsrpSinr(uint16_t cellId,uint16_t rnti,double rsrp,double sinr,uint8_t componentCarrierId){
    double rsrpDbm = -999.0;
    double sinrDb = -999.0;

    if (rsrp > 0){
        rsrpDbm = 10.0 * std::log10(rsrp) + 30.0;
    }

    if (sinr > 0){
        sinrDb = 10.0 * std::log10(sinr);
    }

    g_rsrpMap[rnti] = rsrpDbm;
    g_sinrMap[rnti] = sinrDb;
}

int
main(int argc, char* argv[]){
    uint32_t ueCount = 1;

    std::string ueTracePath = "/home/ns3/my-ns3-project/output/ue_trace.csv";
    std::string bsLoadPath = "/home/ns3/my-ns3-project/output/bs_load.csv";
    

    double hysteresis = 3.0;      // dB
    uint16_t timeToTriggerMs = 256;
    double simTime = 400000.0;  //運行time

    CommandLine cmd(__FILE__);
    cmd.AddValue("ueCount", "Number of UE nodes", ueCount);
    cmd.AddValue("simulationTime", "Total simulation time in seconds", simTime);
    cmd.AddValue("logInterval", "Logging interval in seconds", g_logInterval);
    cmd.AddValue("hysteresis", "A3 hysteresis in dB", hysteresis);
    cmd.AddValue("timeToTriggerMs", "A3 TimeToTrigger in ms", timeToTriggerMs);
    cmd.AddValue("ueTracePath", "UE trace CSV output path", ueTracePath);
    cmd.AddValue("bsLoadPath", "BS load CSV output path", bsLoadPath);
    cmd.Parse(argc, argv);

    g_simulationTime = simTime;

    Ptr<PointToPointEpcHelper> epcHelper = CreateObject<PointToPointEpcHelper>();
    Ptr<LteHelper> lteHelper = CreateObject<LteHelper>();

    lteHelper->SetEpcHelper(epcHelper);
    lteHelper->SetHandoverAlgorithmType("ns3::A3RsrpHandoverAlgorithm");
    lteHelper->SetHandoverAlgorithmAttribute("Hysteresis", DoubleValue(hysteresis));
    lteHelper->SetHandoverAlgorithmAttribute("TimeToTrigger",
                                             TimeValue(MilliSeconds(timeToTriggerMs)));

    
    lteHelper->SetAttribute("PathlossModel",
                            StringValue("ns3::FriisSpectrumPropagationLossModel"));

    SetupBaseStations();
    //SetupUeStaticMobility(ueCount);
    SetupUeMoveRight(ueCount);

    InternetStackHelper internet;
    internet.Install(g_ueNodes);

    g_enbDevs = lteHelper->InstallEnbDevice(g_enbNodes);
    g_ueDevs = lteHelper->InstallUeDevice(g_ueNodes);

    for (uint32_t i = 0; i < g_ueDevs.GetN(); ++i){
    Ptr<LteUeNetDevice> ueDev =
        g_ueDevs.Get(i)->GetObject<LteUeNetDevice>();

    ueDev->GetPhy()->TraceConnectWithoutContext(
        "ReportCurrentCellRsrpSinr",
        MakeCallback(&ReportUeRsrpSinr));
    }


    //TxPower（dBm）
    std::vector<double> txPowers = {
        60.0
    };

    for (uint32_t i = 0; i < g_enbDevs.GetN(); ++i)
    {
        Ptr<LteEnbNetDevice> enbDev = g_enbDevs.Get(i)->GetObject<LteEnbNetDevice>();
        enbDev->GetPhy()->SetAttribute("TxPower", DoubleValue(txPowers[i]));
        g_cellIdToBsIndex[enbDev->GetCellId()] = i;
    }

    // UE IP
    Ipv4InterfaceContainer ueIpIfaces;
    ueIpIfaces = epcHelper->AssignUeIpv4Address(NetDeviceContainer(g_ueDevs));

    Ptr<Node> pgw = epcHelper->GetPgwNode();

    NodeContainer remoteHostContainer;
    remoteHostContainer.Create(1);
    Ptr<Node> remoteHost = remoteHostContainer.Get(0);

    InternetStackHelper internetRemote;
    internetRemote.Install(remoteHostContainer);

    PointToPointHelper p2ph;
    p2ph.SetDeviceAttribute("DataRate", StringValue("100Gb/s"));
    p2ph.SetChannelAttribute("Delay", StringValue("10ms"));

    NetDeviceContainer internetDevices = p2ph.Install(pgw, remoteHost);

    Ipv4AddressHelper ipv4h;
    ipv4h.SetBase("1.0.0.0", "255.0.0.0");
    Ipv4InterfaceContainer internetIfaces = ipv4h.Assign(internetDevices);

    Ipv4StaticRoutingHelper ipv4RoutingHelper;
    Ptr<Ipv4StaticRouting> remoteHostStaticRouting =
        ipv4RoutingHelper.GetStaticRouting(remoteHost->GetObject<Ipv4>());
    remoteHostStaticRouting->AddNetworkRouteTo(Ipv4Address("7.0.0.0"),
                                               Ipv4Mask("255.0.0.0"),
                                               1);

    for (uint32_t i = 0; i < g_ueNodes.GetN(); ++i)
    {
        Ptr<Node> ueNode = g_ueNodes.Get(i);
        Ptr<Ipv4StaticRouting> ueStaticRouting =
            ipv4RoutingHelper.GetStaticRouting(ueNode->GetObject<Ipv4>());
        ueStaticRouting->SetDefaultRoute(epcHelper->GetUeDefaultGatewayAddress(), 1);
    }

 
    lteHelper->AttachToClosestEnb(g_ueDevs, g_enbDevs);

    uint16_t dlPort = 1100;
    ApplicationContainer clientApps;
    ApplicationContainer serverApps;

    for (uint32_t u = 0; u < g_ueNodes.GetN(); ++u)
    {
        UdpServerHelper dlPacketSinkHelper(dlPort);
        serverApps.Add(dlPacketSinkHelper.Install(g_ueNodes.Get(u)));

        UdpClientHelper dlClient(ueIpIfaces.GetAddress(u), dlPort);
        dlClient.SetAttribute("Interval", TimeValue(MilliSeconds(50)));
        dlClient.SetAttribute("MaxPackets", UintegerValue(1000000));
        dlClient.SetAttribute("PacketSize", UintegerValue(512));
        clientApps.Add(dlClient.Install(remoteHost));

        ++dlPort;
    }

    serverApps.Start(Seconds(0.1));
    clientApps.Start(Seconds(0.2));
    serverApps.Stop(Seconds(g_simulationTime - 0.1));
    clientApps.Stop(Seconds(g_simulationTime - 0.1));

    Config::Connect("/NodeList/*/DeviceList/*/LteEnbRrc/HandoverStart",
                    MakeCallback(&NotifyHandoverStartEnb));
    Config::Connect("/NodeList/*/DeviceList/*/LteEnbRrc/HandoverEndOk",
                    MakeCallback(&NotifyHandoverEndOkEnb));
    Config::Connect("/NodeList/*/DeviceList/*/LteUeRrc/ConnectionEstablished",
                    MakeCallback(&NotifyConnectionEstablishedUe));

    g_ueTraceFile.open(ueTracePath.c_str(), std::ios::out);
    g_bsLoadFile.open(bsLoadPath.c_str(), std::ios::out);

    if (!g_ueTraceFile.is_open() || !g_bsLoadFile.is_open())
    {
        NS_LOG_ERROR("Failed to open output files. Check output directory path.");
        return 1;
    }

    g_ueTraceFile << "time,ueId,x,y,z,servingCellId,servingBsIndex,rsrp,sinr,txPower" << std::endl;
    g_bsLoadFile << "time,bsIndex,cellId,x,y,z,load" << std::endl;

    Simulator::Schedule(Seconds(0.0), &LogState);

    Simulator::Stop(Seconds(g_simulationTime));
    Simulator::Run();
    Simulator::Destroy();

    g_ueTraceFile.close();
    g_bsLoadFile.close();   

    std::cout << "LTE simulation completed." << std::endl;
    std::cout << "UE trace saved to: " << ueTracePath << std::endl;
    std::cout << "BS load saved to: " << bsLoadPath << std::endl;

    return 0;
}