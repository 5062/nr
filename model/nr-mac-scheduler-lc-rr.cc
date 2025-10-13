// Copyright (c) 2023 Centre Tecnologic de Telecomunicacions de Catalunya (CTTC)
//
// SPDX-License-Identifier: GPL-2.0-only

#include "nr-mac-scheduler-lc-rr.h"

#include "ns3/log.h"

namespace ns3
{

NS_LOG_COMPONENT_DEFINE("NrMacSchedulerLcRR");
NS_OBJECT_ENSURE_REGISTERED(NrMacSchedulerLcRR);

NrMacSchedulerLcRR::NrMacSchedulerLcRR()
    : NrMacSchedulerLcAlgorithm()
{
    NS_LOG_FUNCTION(this);
}

NrMacSchedulerLcRR::~NrMacSchedulerLcRR()
{
}

TypeId
NrMacSchedulerLcRR::GetTypeId()
{
    static TypeId tid = TypeId("ns3::NrMacSchedulerLcRR")
                            .SetParent<NrMacSchedulerLcAlgorithm>()
                            .AddConstructor<NrMacSchedulerLcRR>();
    return tid;
}

std::vector<NrMacSchedulerLcAlgorithm::Assignation>
NrMacSchedulerLcRR::AssignBytesToDlLC(const std::unordered_map<uint8_t, LCGPtr>& ueLCG,
                                      uint32_t tbs,
                                      [[maybe_unused]] Time slotPeriod) const
{
    return AssignBytesToLC(ueLCG, tbs);
}

std::vector<NrMacSchedulerLcAlgorithm::Assignation>
NrMacSchedulerLcRR::AssignBytesToUlLC(const std::unordered_map<uint8_t, LCGPtr>& ueLCG,
                                      uint32_t tbs) const
{
    return AssignBytesToLC(ueLCG, tbs);
}

std::vector<NrMacSchedulerLcAlgorithm::Assignation>
NrMacSchedulerLcRR::AssignBytesToLC(const std::unordered_map<uint8_t, LCGPtr>& ueLCG,
                                    uint32_t tbs) const
{
    NS_LOG_FUNCTION(this);
    GetSecond GetLCG;

    std::vector<NrMacSchedulerLcAlgorithm::Assignation> ret;

    NS_LOG_INFO("To distribute: " << tbs << " bytes over " << ueLCG.size() << " LCG");

    std::map<std::pair<uint8_t, uint8_t>, std::pair<uint32_t, uint32_t>> activeLc;
    for (const auto& lcg : ueLCG)
    {
        std::vector<uint8_t> lcs = GetLCG(lcg)->GetLCId();
        for (const auto& lcId : lcs)
        {
            if (GetLCG(lcg)->GetTotalSizeOfLC(lcId) > 0)
            {
                // Add some extra MAC overhead to prevent issues in RLC AM (+3)
                activeLc[{lcg.first, lcId}] = {GetLCG(lcg)->GetTotalSizeOfLC(lcId) + 3, 0};
            }
        }
    }

    if (activeLc.empty())
    {
        return ret;
    }

    while (tbs > 0)
    {
        auto numActive = std::count_if(activeLc.begin(), activeLc.end(), [](auto a) {
            return a.second.first > 0;
        });
        if (numActive == 0)
        {
            break;
        }
        uint32_t assignBlockSize = tbs / numActive;
        for (auto& activeLcEntry : activeLc)
        {
            if (activeLcEntry.second.first > 0)
            {
                assignBlockSize = std::min(assignBlockSize, activeLcEntry.second.first);
            }
        }
        if (assignBlockSize == 0)
        {
            break;
        }
        for (auto& activeLcEntry : activeLc)
        {
            auto& unallocatedBufferQueueSize = activeLcEntry.second.first;
            auto& allocatedBytesLc = activeLcEntry.second.second;

            // If buffer was fully assigned, we skip it
            if (unallocatedBufferQueueSize == 0)
            {
                numActive -= 1;
                continue;
            }

            // Assign one byte
            tbs -= assignBlockSize;
            unallocatedBufferQueueSize -= assignBlockSize;
            allocatedBytesLc += assignBlockSize;
        }
    }
    uint32_t leftoverBytes = tbs / activeLc.size();
    for (auto& activeLcEntry : activeLc)
    {
        const auto lcg = activeLcEntry.first.first;
        const auto lcId = activeLcEntry.first.second;
        const auto amountPerLC = activeLcEntry.second.second + leftoverBytes;
        ret.emplace_back(lcg, lcId, amountPerLC);
        NS_LOG_INFO("Assigned to LCID " << static_cast<uint32_t>(lcId) << " inside LCG "
                                        << static_cast<uint32_t>(lcg) << " an amount of "
                                        << amountPerLC << " B");
    }
    return ret;
}

}; // namespace ns3
