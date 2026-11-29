/*
 * Copyright (C) 2017 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <android-base/file.h>
#include <android-base/logging.h>
#include <android-base/properties.h>
#include <android-base/stringprintf.h>
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <thread>

#include "perfmgr/AdpfConfig.h"
#include "perfmgr/FileNode.h"
#include "perfmgr/HintManager.h"
#include "perfmgr/PropertyNode.h"

namespace android {
namespace perfmgr {

using std::literals::chrono_literals::operator""ms;

using testing::Eq;
using testing::Optional;

constexpr auto kSLEEP_TOLERANCE_MS = 50ms;

constexpr char kJSON_RAW[] = R"(
{
    "Nodes": [
        {
            "Name": "CPUCluster0MinFreq",
            "Path": "/sys/devices/system/cpu/cpu0/cpufreq/scaling_min_freq",
            "Values": [
                "1512000",
                "1134000",
                "384000"
            ],
            "DefaultIndex": 2,
            "ResetOnInit": true
        },
        {
            "Name": "CPUCluster1MinFreq",
            "Paths": ["/sys/devices/system/cpu/cpu4/cpufreq/scaling_min_freq"],
            "Values": [
                "1512000",
                "1134000",
                "384000"
            ],
            "HoldFd": true,
            "AllowFailure": true
        },
        {
            "Name": "ModeProperty",
            "Paths": ["vendor.pwhal.mode"],
            "Values": [
                "HIGH",
                "LOW",
                "NONE"
            ],
            "Type": "Property"
        },
        {
            "Name": "TestEnableProperty",
            "Paths": ["vendor.pwhal.enable.test"],
            "Values": [
                "0",
                "1"
            ],
            "Type": "Property",
            "ResetOnInit": true
        }
    ],
    "Actions": [
        {
            "PowerHint": "INTERACTION",
            "Node": "CPUCluster1MinFreq",
            "Value": "1134000",
            "Duration": 800
        },
        {
            "PowerHint": "INTERACTION",
            "Node": "ModeProperty",
            "Value": "LOW",
            "Duration": 800
        },
        {
            "PowerHint": "LAUNCH",
            "Node": "CPUCluster0MinFreq",
            "Value": "1134000",
            "EnableProperty": "vendor.pwhal.enable.no_exist",
            "Duration": 500
        },
        {
            "PowerHint": "LAUNCH",
            "Node": "ModeProperty",
            "Value": "HIGH",
            "Duration": 500
        },
        {
            "PowerHint": "LAUNCH",
            "Node": "CPUCluster1MinFreq",
            "Value": "1512000",
            "EnableProperty": "vendor.pwhal.enable.test",
            "Duration": 2000
        },
        {
            "PowerHint": "DISABLE_LAUNCH_ACT2",
            "Node": "TestEnableProperty",
            "Value": "0",
            "Duration": 0
        },
        {
            "PowerHint": "MASK_LAUNCH_MODE",
            "Type": "MaskHint",
            "Value": "LAUNCH"
        },
        {
            "PowerHint": "MASK_LAUNCH_INTERACTION_MODE",
            "Type": "MaskHint",
            "Value": "LAUNCH"
        },
        {
            "PowerHint": "MASK_LAUNCH_INTERACTION_MODE",
            "Type": "MaskHint",
            "Value": "INTERACTION"
        },
        {
            "PowerHint": "END_LAUNCH_MODE",
            "Type": "EndHint",
            "Value": "LAUNCH"
        },
        {
            "PowerHint": "DO_LAUNCH_MODE",
            "Type": "DoHint",
            "Value": "LAUNCH"
        },
        {
            "PowerHint": "ENABLE_FLAG_ACTION",
            "Node": "ModeProperty",
            "Value": "LOW",
            "EnableFlag": "test_flag",
            "Duration": 0
        },
        {
            "PowerHint": "DISABLE_FLAG_ACTION",
            "Node": "ModeProperty",
            "Value": "LOW",
            "DisableFlag": "test_flag",
            "Duration": 0
        },
    ]
}
)";

constexpr char kJSON_ADPF[] = R"(
{
    "Nodes": [
        {
            "Name": "OTHER",
            "Paths": ["<AdpfConfig>:OTHER"],
            "Values": [
                "ADPF_DEFAULT"
            ],
            "Type": "Event"
        },
        {
            "Name": "SURFACEFLINGER",
            "Paths": ["<AdpfConfig>:SURFACEFLINGER"],
            "Values": [
                "ADPF_DEFAULT",
                "ADPF_SF"
            ],
            "Type": "Event"
        }
    ],
    "Actions": [
        {
        "PowerHint": "SF_PLAYING",
        "Node": "SURFACEFLINGER",
        "Duration": 0,
        "Value": "ADPF_SF"
        },
        {
        "PowerHint": "SF_RESET",
        "Node": "SURFACEFLINGER",
        "Duration": 0,
        "Value": "ADPF_DEFAULT"
        }
    ],
    "AdpfConfig": [
        {
            "Name": "ADPF_DEFAULT",
            "PID_On": true,
            "PID_Po": 5.0,
            "PID_Pu": 3.0,
            "PID_I": 0.001,
            "PID_I_Init": 200,
            "PID_I_High": 512,
            "PID_I_Low": -120,
            "PID_Do": 500.0,
            "PID_Du": 0.0,
            "SamplingWindow_P": 1,
            "SamplingWindow_I": 0,
            "SamplingWindow_D": 1,
            "UclampMin_On": true,
            "UclampMin_Init": 100,
            "UclampMin_LoadUp": 200,
            "UclampMin_LoadReset": 300,
            "UclampMin_High": 384,
            "UclampMin_Low": 0,
            "ReportingRateLimitNs": 166666660,
            "TargetTimeFactor": 1.0,
            "StaleTimeFactor": 10.0,
            "GpuBoost": true,
            "GpuCapacityBoostMax": 325000,
            "GpuCapacityLoadUpHeadroom": 1000,
            "HeuristicBoost_On": true,
            "HBoostModerateJankThreshold": 4,
            "HBoostOffMaxAvgDurRatio": 4.0,
            "HBoostSevereJankPidPu": 0.5,
            "HBoostSevereJankThreshold": 2,
            "HBoostUclampMinCeilingRange": [480, 800],
            "HBoostUclampMinFloorRange": [200, 400],
            "JankCheckTimeFactor": 1.2,
            "LowFrameRateThreshold": 25,
            "MaxRecordsNum": 50,
            "HeuristicRampup": true,
            "DefaultRampupMult": 1,
            "HighRampupMult": 4
        },
        {
            "Name": "ADPF_SF",
            "PID_On": false,
            "PID_Po": 0,
            "PID_Pu": 0,
            "PID_I": 0,
            "PID_I_Init": 0,
            "PID_I_High": 0,
            "PID_I_Low": 0,
            "PID_Do": 0,
            "PID_Du": 0,
            "SamplingWindow_P": 0,
            "SamplingWindow_I": 0,
            "SamplingWindow_D": 0,
            "UclampMin_On": true,
            "UclampMin_Init": 200,
            "UclampMin_LoadUp": 157,
            "UclampMin_LoadReset": 157,
            "UclampMin_High": 157,
            "UclampMin_Low": 157,
            "ReportingRateLimitNs": 83333330,
            "TargetTimeFactor": 1.4,
            "StaleTimeFactor": 5.0
        },
        {
            "Name": "SF_VIDEO_30FPS",
            "PID_On": true,
            "PID_Po": 5.0,
            "PID_Pu": 3.0,
            "PID_I": 0.001,
            "PID_I_Init": 200,
            "PID_I_High": 512,
            "PID_I_Low": -120,
            "PID_Do": 500.0,
            "PID_Du": 300.0,
            "SamplingWindow_P": 0,
            "SamplingWindow_I": 0,
            "SamplingWindow_D": 0,
            "UclampMin_On": true,
            "UclampMin_Init": 200,
            "UclampMin_LoadUp": 157,
            "UclampMin_LoadReset": 157,
            "UclampMin_High": 480,
            "UclampMin_Low": 240,
            "ReportingRateLimitNs": 83333330,
            "TargetTimeFactor": 1.4,
            "StaleTimeFactor": 5.0,
            "GpuBoost": false,
            "GpuCapacityBoostMax": 32500,
            "HeuristicBoost_On": true,
            "HBoostModerateJankThreshold": 4,
            "HBoostOffMaxAvgDurRatio": 4.0,
            "HBoostSevereJankPidPu": 0.5,
            "HBoostSevereJankThreshold": 2,
            "HBoostUclampMinCeilingRange": [480, 800],
            "HBoostUclampMinFloorRange": [200, 400],
            "JankCheckTimeFactor": 1.2,
            "LowFrameRateThreshold": 25,
            "MaxRecordsNum": 50
        }
    ],
    "GpuSysfsPath" : "/sys/devices/platform/123.abc",
    "OtherConfigs": {
        "EnableMetricCollection": true,
        "MaxNumOfCachedSessionMetrics": 100,
        "EnableSFPreferHighCap": true
    }
}
)";

class HintManagerTest : public ::testing::Test, public HintManager {
  protected:
    HintManagerTest()
        : HintManager(nullptr, std::unordered_map<std::string, Hint>{},
                      std::vector<std::shared_ptr<AdpfConfig>>(), tag_adpfs_, other_configs_) {
        android::base::SetMinimumLogSeverity(android::base::VERBOSE);
        prop_ = "vendor.pwhal.mode";
    }

    virtual void SetUp() {
        // Set up 3 dummy nodes
        std::unique_ptr<TemporaryFile> tf = std::make_unique<TemporaryFile>();
        nodes_.emplace_back(new FileNode(
            "n0", {tf->path}, {{"n0_value0"}, {"n0_value1"}, {"n0_value2"}}, 2,
            false, false, false));
        files_.emplace_back(std::move(tf));
        tf = std::make_unique<TemporaryFile>();
        nodes_.emplace_back(new FileNode(
            "n1", {tf->path}, {{"n1_value0"}, {"n1_value1"}, {"n1_value2"}}, 2,
            true, true, false, true));
        files_.emplace_back(std::move(tf));
        nodes_.emplace_back(new PropertyNode(
            "n2", {prop_}, {{"n2_value0"}, {"n2_value1"}, {"n2_value2"}}, 2,
            true));
        nm_ = new NodeLooperThread(std::move(nodes_));
        // Set up dummy actions
        // "INTERACTION"
        // Node0, value1, 800ms
        // Node1, value1, forever
        // Node2, value1, 800ms
        // "LAUNCH"
        // Node0, value0, forever
        // Node1, value0, 400ms
        // Node2, value0, 400ms
        actions_["INTERACTION"].node_actions =
                std::vector<NodeAction>{{0, 1, 800ms}, {1, 1, 0ms}, {2, 1, 800ms}};
        actions_["LAUNCH"].node_actions =
                std::vector<NodeAction>{{0, 0, 0ms}, {1, 0, 400ms}, {2, 0, 400ms}};

        // Prepare dummy files to replace the nodes' path in example json_doc
        files_.emplace_back(std::make_unique<TemporaryFile>());
        files_.emplace_back(std::make_unique<TemporaryFile>());
        // replace file path
        json_doc_ = kJSON_RAW;
        std::string from =
            "/sys/devices/system/cpu/cpu0/cpufreq/scaling_min_freq";
        size_t start_pos = json_doc_.find(from);
        json_doc_.replace(start_pos, from.length(), files_[0 + 2]->path);
        from = "/sys/devices/system/cpu/cpu4/cpufreq/scaling_min_freq";
        start_pos = json_doc_.find(from);
        json_doc_.replace(start_pos, from.length(), files_[1 + 2]->path);
        EXPECT_TRUE(android::base::SetProperty(prop_, "")) << "failed to clear property";
    }

    virtual void TearDown() {
        actions_.clear();
        nodes_.clear();
        files_.clear();
        nm_ = nullptr;
        tag_adpfs_.clear();
    }
    sp<NodeLooperThread> nm_;
    std::unordered_map<std::string, Hint> actions_;
    std::vector<std::unique_ptr<Node>> nodes_;
    std::vector<std::unique_ptr<TemporaryFile>> files_;
    std::string json_doc_;
    std::string prop_;
    std::unordered_map<std::string, std::shared_ptr<AdpfConfig>> tag_adpfs_;
    OtherConfigs other_configs_;
};

#define VERIFY_PROPERTY_VALUE(path, expected_value)           \
    {                                                         \
        std::string s = android::base::GetProperty(path, ""); \
        EXPECT_EQ(expected_value, s);                         \
    }

#define VERIFY_PROPERTY_VALUE_NE(path, expected_value)        \
    {                                                         \
        std::string s = android::base::GetProperty(path, ""); \
        EXPECT_NE(expected_value, s);                         \
    }

#define VERIFY_PATH_VALUE(path, expected_value)                                    \
    {                                                                              \
        std::string s;                                                             \
        EXPECT_TRUE(android::base::ReadFileToString(path, &s)) << strerror(errno); \
        EXPECT_EQ(expected_value, s);                                              \
    }

#define VERIFY_STATS(stats, expected_count, expected_duration_min, expected_duration_max) \
    {                                                                                     \
        EXPECT_EQ(stats.count, expected_count);                                           \
        EXPECT_GE(stats.duration_ms, expected_duration_min);                              \
        EXPECT_LT(stats.duration_ms, expected_duration_max);                              \
    }

// Test GetHints
TEST_F(HintManagerTest, GetHintsTest) {
    HintManager hm(nm_, actions_, std::vector<std::shared_ptr<AdpfConfig>>(), tag_adpfs_,
                   other_configs_);
    EXPECT_TRUE(hm.Start());
    std::vector<std::string> hints = hm.GetHints();
    EXPECT_TRUE(hm.IsRunning());
    EXPECT_EQ(2u, hints.size());
    EXPECT_NE(std::find(hints.begin(), hints.end(), "INTERACTION"), hints.end());
    EXPECT_NE(std::find(hints.begin(), hints.end(), "LAUNCH"), hints.end());
}

// Test GetHintStats
TEST_F(HintManagerTest, GetHintStatsTest) {
    auto hm = std::make_unique<HintManager>(
            nm_, actions_, std::vector<std::shared_ptr<AdpfConfig>>(), tag_adpfs_, other_configs_);
    EXPECT_TRUE(InitHintStatus(hm));
    EXPECT_TRUE(hm->Start());
    HintStats launch_stats(hm->GetHintStats("LAUNCH"));
    EXPECT_EQ(0, launch_stats.count);
    EXPECT_EQ(0, launch_stats.duration_ms);
    HintStats interaction_stats(hm->GetHintStats("INTERACTION"));
    EXPECT_EQ(0, interaction_stats.count);
    EXPECT_EQ(0, interaction_stats.duration_ms);
}

// Test initialization of default values
TEST_F(HintManagerTest, HintInitDefaultTest) {
    HintManager hm(nm_, actions_, std::vector<std::shared_ptr<AdpfConfig>>(), tag_adpfs_,
                   other_configs_);
    EXPECT_TRUE(hm.Start());
    std::this_thread::sleep_for(kSLEEP_TOLERANCE_MS);
    EXPECT_TRUE(hm.IsRunning());
    VERIFY_PATH_VALUE(files_[0]->path, "");
    VERIFY_PATH_VALUE(files_[1]->path, "n1_value2");
    VERIFY_PROPERTY_VALUE(prop_, "n2_value2");
}

// Test IsHintSupported
TEST_F(HintManagerTest, HintSupportedTest) {
    HintManager hm(nm_, actions_, std::vector<std::shared_ptr<AdpfConfig>>(), tag_adpfs_,
                   other_configs_);
    EXPECT_TRUE(hm.IsHintSupported("INTERACTION"));
    EXPECT_TRUE(hm.IsHintSupported("LAUNCH"));
    EXPECT_FALSE(hm.IsHintSupported("NO_SUCH_HINT"));
}

// Test hint/cancel/expire with dummy actions
TEST_F(HintManagerTest, HintTest) {
    auto hm = std::make_unique<HintManager>(
            nm_, actions_, std::vector<std::shared_ptr<AdpfConfig>>(), tag_adpfs_, other_configs_);
    EXPECT_TRUE(InitHintStatus(hm));
    EXPECT_TRUE(hm->Start());
    EXPECT_TRUE(hm->IsRunning());
    EXPECT_TRUE(hm->DoHint("INTERACTION"));
    std::this_thread::sleep_for(kSLEEP_TOLERANCE_MS);
    VERIFY_PATH_VALUE(files_[0]->path, "n0_value1");
    VERIFY_PATH_VALUE(files_[1]->path, "n1_value1");
    VERIFY_PROPERTY_VALUE(prop_, "n2_value1");
    // this won't change the expire time of INTERACTION hint
    EXPECT_TRUE(hm->DoHint("INTERACTION", 200ms));
    // now place new hint
    EXPECT_TRUE(hm->DoHint("LAUNCH"));
    std::this_thread::sleep_for(kSLEEP_TOLERANCE_MS);
    VERIFY_PATH_VALUE(files_[0]->path, "n0_value0");
    VERIFY_PATH_VALUE(files_[1]->path, "n1_value0");
    VERIFY_PROPERTY_VALUE(prop_, "n2_value0");
    EXPECT_TRUE(hm->DoHint("LAUNCH", 500ms));
    // "LAUNCH" node1 not expired
    std::this_thread::sleep_for(400ms);
    VERIFY_PATH_VALUE(files_[0]->path, "n0_value0");
    VERIFY_PATH_VALUE(files_[1]->path, "n1_value0");
    VERIFY_PROPERTY_VALUE(prop_, "n2_value0");
    // "LAUNCH" node1 expired
    std::this_thread::sleep_for(100ms + kSLEEP_TOLERANCE_MS);
    VERIFY_PATH_VALUE(files_[0]->path, "n0_value0");
    VERIFY_PATH_VALUE(files_[1]->path, "n1_value1");
    VERIFY_PROPERTY_VALUE(prop_, "n2_value1");
    EXPECT_TRUE(hm->EndHint("LAUNCH"));
    std::this_thread::sleep_for(kSLEEP_TOLERANCE_MS);
    // "LAUNCH" canceled
    VERIFY_PATH_VALUE(files_[0]->path, "n0_value1");
    VERIFY_PATH_VALUE(files_[1]->path, "n1_value1");
    VERIFY_PROPERTY_VALUE(prop_, "n2_value1");
    std::this_thread::sleep_for(200ms);
    // "INTERACTION" node0 expired
    VERIFY_PATH_VALUE(files_[0]->path, "n0_value2");
    VERIFY_PATH_VALUE(files_[1]->path, "n1_value1");
    VERIFY_PROPERTY_VALUE(prop_, "n2_value2");
    EXPECT_TRUE(hm->EndHint("INTERACTION"));
    std::this_thread::sleep_for(kSLEEP_TOLERANCE_MS);
    // "INTERACTION" canceled
    VERIFY_PATH_VALUE(files_[0]->path, "n0_value2");
    VERIFY_PATH_VALUE(files_[1]->path, "n1_value2");
    VERIFY_PROPERTY_VALUE(prop_, "n2_value2");
}

// Test collecting stats with simple actions
TEST_F(HintManagerTest, HintStatsTest) {
    auto hm = std::make_unique<HintManager>(
            nm_, actions_, std::vector<std::shared_ptr<AdpfConfig>>(), tag_adpfs_, other_configs_);
    EXPECT_TRUE(InitHintStatus(hm));
    EXPECT_TRUE(hm->Start());
    EXPECT_TRUE(hm->IsRunning());
    EXPECT_TRUE(hm->DoHint("INTERACTION"));
    std::this_thread::sleep_for(kSLEEP_TOLERANCE_MS);
    VERIFY_PATH_VALUE(files_[0]->path, "n0_value1");
    VERIFY_PATH_VALUE(files_[1]->path, "n1_value1");
    VERIFY_PROPERTY_VALUE(prop_, "n2_value1");
    // now place "LAUNCH" hint with timeout of 500ms
    EXPECT_TRUE(hm->DoHint("LAUNCH", 500ms));
    std::this_thread::sleep_for(kSLEEP_TOLERANCE_MS);
    VERIFY_PATH_VALUE(files_[0]->path, "n0_value0");
    VERIFY_PATH_VALUE(files_[1]->path, "n1_value0");
    VERIFY_PROPERTY_VALUE(prop_, "n2_value0");
    // "LAUNCH" expired
    std::this_thread::sleep_for(500ms + kSLEEP_TOLERANCE_MS);
    VERIFY_PATH_VALUE(files_[0]->path, "n0_value1");
    VERIFY_PATH_VALUE(files_[1]->path, "n1_value1");
    VERIFY_PROPERTY_VALUE(prop_, "n2_value1");
    HintStats launch_stats(hm->GetHintStats("LAUNCH"));
    // Since duration is recorded at the next DoHint,
    // duration should be 0.
    VERIFY_STATS(launch_stats, 1, 0, 100);
    std::this_thread::sleep_for(100ms + kSLEEP_TOLERANCE_MS);
    EXPECT_TRUE(hm->EndHint("INTERACTION"));
    std::this_thread::sleep_for(kSLEEP_TOLERANCE_MS);
    // "INTERACTION" canceled
    VERIFY_PATH_VALUE(files_[0]->path, "n0_value2");
    VERIFY_PATH_VALUE(files_[1]->path, "n1_value2");
    VERIFY_PROPERTY_VALUE(prop_, "n2_value2");
    HintStats interaction_stats(hm->GetHintStats("INTERACTION"));
    VERIFY_STATS(interaction_stats, 1, 800, 900);
    std::this_thread::sleep_for(kSLEEP_TOLERANCE_MS);
    // Second LAUNCH hint sent to get the first duration recorded.
    EXPECT_TRUE(hm->DoHint("LAUNCH"));
    launch_stats = hm->GetHintStats("LAUNCH");
    VERIFY_STATS(launch_stats, 2, 500, 600);
}

// Test parsing nodes
TEST_F(HintManagerTest, ParseNodesTest) {
    std::vector<std::unique_ptr<Node>> nodes = HintManager::ParseNodes(json_doc_);
    EXPECT_EQ(4u, nodes.size());
    EXPECT_EQ("CPUCluster0MinFreq", nodes[0]->GetName());
    EXPECT_EQ("CPUCluster1MinFreq", nodes[1]->GetName());
    EXPECT_THAT(nodes[0]->GetPaths(), testing::ElementsAre(files_[0 + 2]->path));
    EXPECT_THAT(nodes[1]->GetPaths(), testing::ElementsAre(files_[1 + 2]->path));
    EXPECT_EQ("1512000", nodes[0]->GetValues()[0]);
    EXPECT_EQ("1134000", nodes[0]->GetValues()[1]);
    EXPECT_EQ("384000", nodes[0]->GetValues()[2]);
    EXPECT_EQ("1512000", nodes[1]->GetValues()[0]);
    EXPECT_EQ("1134000", nodes[1]->GetValues()[1]);
    EXPECT_EQ("384000", nodes[1]->GetValues()[2]);
    EXPECT_EQ(2u, nodes[0]->GetDefaultIndex());
    EXPECT_EQ(2u, nodes[1]->GetDefaultIndex());
    EXPECT_TRUE(nodes[0]->GetResetOnInit());
    EXPECT_FALSE(nodes[1]->GetResetOnInit());
    // no dynamic_cast intentionally in Android
    EXPECT_FALSE(reinterpret_cast<FileNode*>(nodes[0].get())->GetHoldFd());
    EXPECT_TRUE(reinterpret_cast<FileNode*>(nodes[1].get())->GetHoldFd());
    EXPECT_FALSE(reinterpret_cast<FileNode*>(nodes[0].get())->GetAllowFailure());
    EXPECT_TRUE(reinterpret_cast<FileNode*>(nodes[1].get())->GetAllowFailure());
    EXPECT_EQ("ModeProperty", nodes[2]->GetName());
    EXPECT_THAT(nodes[2]->GetPaths(), testing::ElementsAre(prop_));
    EXPECT_EQ("HIGH", nodes[2]->GetValues()[0]);
    EXPECT_EQ("LOW", nodes[2]->GetValues()[1]);
    EXPECT_EQ("NONE", nodes[2]->GetValues()[2]);
    EXPECT_EQ(2u, nodes[2]->GetDefaultIndex());
    EXPECT_FALSE(nodes[2]->GetResetOnInit());
}

// Test parsing nodes with duplicate name
TEST_F(HintManagerTest, ParseNodesDuplicateNameTest) {
    std::string from = "CPUCluster0MinFreq";
    size_t start_pos = json_doc_.find(from);
    json_doc_.replace(start_pos, from.length(), "CPUCluster1MinFreq");
    std::vector<std::unique_ptr<Node>> nodes = HintManager::ParseNodes(json_doc_);
    EXPECT_EQ(0u, nodes.size());
}

TEST_F(HintManagerTest, ParsePropertyNodesDuplicatNameTest) {
    std::string from = "ModeProperty";
    size_t start_pos = json_doc_.find(from);
    json_doc_.replace(start_pos, from.length(), "CPUCluster1MinFreq");
    std::vector<std::unique_ptr<Node>> nodes = HintManager::ParseNodes(json_doc_);
    EXPECT_EQ(0u, nodes.size());
}

// Test parsing nodes with duplicate path
TEST_F(HintManagerTest, ParseNodesDuplicatePathTest) {
    std::string from = files_[0 + 2]->path;
    size_t start_pos = json_doc_.find(from);
    json_doc_.replace(start_pos, from.length(), files_[1 + 2]->path);
    std::vector<std::unique_ptr<Node>> nodes = HintManager::ParseNodes(json_doc_);
    EXPECT_EQ(0u, nodes.size());
}

// Test parsing file node with duplicate value
TEST_F(HintManagerTest, ParseFileNodesDuplicateValueTest) {
    std::string from = "1512000";
    size_t start_pos = json_doc_.find(from);
    json_doc_.replace(start_pos, from.length(), "1134000");
    std::vector<std::unique_ptr<Node>> nodes = HintManager::ParseNodes(json_doc_);
    EXPECT_EQ(0u, nodes.size());
}

// Test parsing property node with duplicate value
TEST_F(HintManagerTest, ParsePropertyNodesDuplicateValueTest) {
    std::string from = "HIGH";
    size_t start_pos = json_doc_.find(from);
    json_doc_.replace(start_pos, from.length(), "LOW");
    std::vector<std::unique_ptr<Node>> nodes = HintManager::ParseNodes(json_doc_);
    EXPECT_EQ(0u, nodes.size());
}

// Test parsing file node with empty value
TEST_F(HintManagerTest, ParseFileNodesEmptyValueTest) {
    std::string from = "384000";
    size_t start_pos = json_doc_.find(from);
    json_doc_.replace(start_pos, from.length(), "");
    std::vector<std::unique_ptr<Node>> nodes = HintManager::ParseNodes(json_doc_);
    EXPECT_EQ(0u, nodes.size());
}

// Test parsing property node with empty value
TEST_F(HintManagerTest, ParsePropertyNodesEmptyValueTest) {
    std::string from = "LOW";
    size_t start_pos = json_doc_.find(from);
    json_doc_.replace(start_pos, from.length(), "");
    std::vector<std::unique_ptr<Node>> nodes = HintManager::ParseNodes(json_doc_);
    EXPECT_EQ(4u, nodes.size());
    EXPECT_EQ("CPUCluster0MinFreq", nodes[0]->GetName());
    EXPECT_EQ("CPUCluster1MinFreq", nodes[1]->GetName());
    EXPECT_THAT(nodes[0]->GetPaths(), testing::ElementsAre(files_[0 + 2]->path));
    EXPECT_THAT(nodes[1]->GetPaths(), testing::ElementsAre(files_[1 + 2]->path));
    EXPECT_EQ("1512000", nodes[0]->GetValues()[0]);
    EXPECT_EQ("1134000", nodes[0]->GetValues()[1]);
    EXPECT_EQ("384000", nodes[0]->GetValues()[2]);
    EXPECT_EQ("1512000", nodes[1]->GetValues()[0]);
    EXPECT_EQ("1134000", nodes[1]->GetValues()[1]);
    EXPECT_EQ("384000", nodes[1]->GetValues()[2]);
    EXPECT_EQ(2u, nodes[0]->GetDefaultIndex());
    EXPECT_EQ(2u, nodes[1]->GetDefaultIndex());
    EXPECT_TRUE(nodes[0]->GetResetOnInit());
    EXPECT_FALSE(nodes[1]->GetResetOnInit());
    // no dynamic_cast intentionally in Android
    EXPECT_FALSE(reinterpret_cast<FileNode*>(nodes[0].get())->GetHoldFd());
    EXPECT_TRUE(reinterpret_cast<FileNode*>(nodes[1].get())->GetHoldFd());
    EXPECT_FALSE(reinterpret_cast<FileNode*>(nodes[0].get())->GetAllowFailure());
    EXPECT_TRUE(reinterpret_cast<FileNode*>(nodes[1].get())->GetAllowFailure());
    EXPECT_EQ("ModeProperty", nodes[2]->GetName());
    EXPECT_THAT(nodes[2]->GetPaths(), testing::ElementsAre(prop_));
    EXPECT_EQ("HIGH", nodes[2]->GetValues()[0]);
    EXPECT_EQ("", nodes[2]->GetValues()[1]);
    EXPECT_EQ("NONE", nodes[2]->GetValues()[2]);
    EXPECT_EQ(2u, nodes[2]->GetDefaultIndex());
    EXPECT_FALSE(nodes[2]->GetResetOnInit());
}

// Test parsing invalid json for nodes
TEST_F(HintManagerTest, ParseBadFileNodesTest) {
    std::vector<std::unique_ptr<Node>> nodes = HintManager::ParseNodes("invalid json");
    EXPECT_EQ(0u, nodes.size());
    nodes = HintManager::ParseNodes(
        "{\"devices\":{\"15\":[\"armeabi-v7a\"],\"16\":[\"armeabi-v7a\"],"
        "\"26\":[\"armeabi-v7a\",\"arm64-v8a\",\"x86\",\"x86_64\"]}}");
    EXPECT_EQ(0u, nodes.size());
}

// Test parsing actions
TEST_F(HintManagerTest, ParseActionsTest) {
    std::vector<std::unique_ptr<Node>> nodes = HintManager::ParseNodes(json_doc_);
    std::unordered_map<std::string, Hint> actions = HintManager::ParseActions(json_doc_, nodes);
    EXPECT_EQ(9u, actions.size());

    EXPECT_EQ(2u, actions["INTERACTION"].node_actions.size());
    EXPECT_EQ(1u, actions["INTERACTION"].node_actions[0].node_index);
    EXPECT_EQ(1u, actions["INTERACTION"].node_actions[0].value_index);
    EXPECT_EQ(std::chrono::milliseconds(800).count(),
              actions["INTERACTION"].node_actions[0].timeout_ms.count());

    EXPECT_EQ(2u, actions["INTERACTION"].node_actions[1].node_index);
    EXPECT_EQ(1u, actions["INTERACTION"].node_actions[1].value_index);
    EXPECT_EQ(std::chrono::milliseconds(800).count(),
              actions["INTERACTION"].node_actions[1].timeout_ms.count());

    EXPECT_EQ(3u, actions["LAUNCH"].node_actions.size());

    EXPECT_EQ(0u, actions["LAUNCH"].node_actions[0].node_index);
    EXPECT_EQ(1u, actions["LAUNCH"].node_actions[0].value_index);
    EXPECT_EQ(std::chrono::milliseconds(500).count(),
              actions["LAUNCH"].node_actions[0].timeout_ms.count());

    EXPECT_EQ(2u, actions["LAUNCH"].node_actions[1].node_index);
    EXPECT_EQ(0u, actions["LAUNCH"].node_actions[1].value_index);
    EXPECT_EQ(std::chrono::milliseconds(500).count(),
              actions["LAUNCH"].node_actions[1].timeout_ms.count());

    EXPECT_EQ(1u, actions["LAUNCH"].node_actions[2].node_index);
    EXPECT_EQ(0u, actions["LAUNCH"].node_actions[2].value_index);
    EXPECT_EQ(std::chrono::milliseconds(2000).count(),
              actions["LAUNCH"].node_actions[2].timeout_ms.count());
    EXPECT_EQ("vendor.pwhal.enable.test", actions["LAUNCH"].node_actions[2].enable_property);

    EXPECT_EQ(1u, actions["MASK_LAUNCH_MODE"].hint_actions.size());
    EXPECT_EQ(HintActionType::MaskHint, actions["MASK_LAUNCH_MODE"].hint_actions[0].type);
    EXPECT_EQ("LAUNCH", actions["MASK_LAUNCH_MODE"].hint_actions[0].value);

    EXPECT_EQ(2u, actions["MASK_LAUNCH_INTERACTION_MODE"].hint_actions.size());
    EXPECT_EQ(HintActionType::MaskHint,
              actions["MASK_LAUNCH_INTERACTION_MODE"].hint_actions[0].type);
    EXPECT_EQ("LAUNCH", actions["MASK_LAUNCH_INTERACTION_MODE"].hint_actions[0].value);
    EXPECT_EQ(HintActionType::MaskHint,
              actions["MASK_LAUNCH_INTERACTION_MODE"].hint_actions[1].type);
    EXPECT_EQ("INTERACTION", actions["MASK_LAUNCH_INTERACTION_MODE"].hint_actions[1].value);

    EXPECT_EQ(1u, actions["DO_LAUNCH_MODE"].hint_actions.size());
    EXPECT_EQ(HintActionType::DoHint, actions["DO_LAUNCH_MODE"].hint_actions[0].type);
    EXPECT_EQ("LAUNCH", actions["DO_LAUNCH_MODE"].hint_actions[0].value);

    EXPECT_EQ(1u, actions["END_LAUNCH_MODE"].hint_actions.size());
    EXPECT_EQ(HintActionType::EndHint, actions["END_LAUNCH_MODE"].hint_actions[0].type);
    EXPECT_EQ("LAUNCH", actions["END_LAUNCH_MODE"].hint_actions[0].value);
}

// Test parsing actions with duplicate File node
TEST_F(HintManagerTest, ParseActionDuplicateFileNodeTest) {
    std::string from = R"("Node": "CPUCluster0MinFreq")";
    size_t start_pos = json_doc_.find(from);
    json_doc_.replace(start_pos, from.length(), R"("Node": "CPUCluster1MinFreq")");
    std::vector<std::unique_ptr<Node>> nodes = HintManager::ParseNodes(json_doc_);
    EXPECT_EQ(4u, nodes.size());
    auto actions = HintManager::ParseActions(json_doc_, nodes);
    EXPECT_EQ(0u, actions.size());
}

// Test parsing actions with duplicate Property node
TEST_F(HintManagerTest, ParseActionDuplicatePropertyNodeTest) {
    std::string from = R"("Node": "CPUCluster0MinFreq")";
    size_t start_pos = json_doc_.find(from);
    json_doc_.replace(start_pos, from.length(), R"("Node": "ModeProperty")");
    auto nodes = HintManager::ParseNodes(json_doc_);
    EXPECT_EQ(4u, nodes.size());
    auto actions = HintManager::ParseActions(json_doc_, nodes);
    EXPECT_EQ(0u, actions.size());
}

// Test parsing invalid json for actions
TEST_F(HintManagerTest, ParseBadActionsTest) {
    std::vector<std::unique_ptr<Node>> nodes = HintManager::ParseNodes(json_doc_);
    auto actions = HintManager::ParseActions("invalid json", nodes);
    EXPECT_EQ(0u, actions.size());
    actions = HintManager::ParseActions(
        "{\"devices\":{\"15\":[\"armeabi-v7a\"],\"16\":[\"armeabi-v7a\"],"
        "\"26\":[\"armeabi-v7a\",\"arm64-v8a\",\"x86\",\"x86_64\"]}}",
        nodes);
    EXPECT_EQ(0u, actions.size());
}

// Test hint/cancel/expire with json config
TEST_F(HintManagerTest, GetFromJSONTest) {
    TemporaryFile json_file;
    ASSERT_TRUE(android::base::WriteStringToFile(json_doc_, json_file.path))
        << strerror(errno);
    HintManager *hm = HintManager::GetFromJSON(json_file.path, false);
    EXPECT_NE(nullptr, hm);
    EXPECT_FALSE(hm->IsRunning());
    EXPECT_TRUE(hm->Start());
    EXPECT_TRUE(hm->IsRunning());
    hm = HintManager::GetFromJSON(json_file.path);
    EXPECT_NE(nullptr, hm);
    EXPECT_TRUE(hm->IsRunning());
    std::this_thread::sleep_for(kSLEEP_TOLERANCE_MS);
    EXPECT_TRUE(hm->IsRunning());
    // Initial default value on Node0
    VERIFY_PATH_VALUE(files_[0 + 2]->path, "384000");
    VERIFY_PATH_VALUE(files_[1 + 2]->path, "");
    VERIFY_PROPERTY_VALUE(prop_, "");
    // Do INTERACTION
    EXPECT_TRUE(hm->DoHint("INTERACTION"));
    std::this_thread::sleep_for(kSLEEP_TOLERANCE_MS);
    VERIFY_PATH_VALUE(files_[0 + 2]->path, "384000");
    VERIFY_PATH_VALUE(files_[1 + 2]->path, "1134000");
    VERIFY_PROPERTY_VALUE(prop_, "LOW");
    // Do LAUNCH
    VERIFY_PROPERTY_VALUE("vendor.pwhal.enable.test", "1");
    EXPECT_TRUE(hm->DoHint("LAUNCH"));
    std::this_thread::sleep_for(kSLEEP_TOLERANCE_MS);
    VERIFY_PATH_VALUE(files_[0 + 2]->path, "1134000");
    VERIFY_PATH_VALUE(files_[1 + 2]->path, "1512000");
    VERIFY_PROPERTY_VALUE(prop_, "HIGH");
    std::this_thread::sleep_for(500ms);
    // "LAUNCH" node0 expired
    VERIFY_PATH_VALUE(files_[0 + 2]->path, "384000");
    VERIFY_PATH_VALUE(files_[1 + 2]->path, "1512000");
    VERIFY_PROPERTY_VALUE(prop_, "LOW");
    EXPECT_TRUE(hm->EndHint("LAUNCH"));
    std::this_thread::sleep_for(kSLEEP_TOLERANCE_MS);
    // "LAUNCH" canceled
    VERIFY_PATH_VALUE(files_[0 + 2]->path, "384000");
    VERIFY_PATH_VALUE(files_[1 + 2]->path, "1134000");
    VERIFY_PROPERTY_VALUE(prop_, "LOW");
    std::this_thread::sleep_for(300ms);
    // "INTERACTION" node1 expired
    VERIFY_PATH_VALUE(files_[0 + 2]->path, "384000");
    VERIFY_PATH_VALUE(files_[1 + 2]->path, "384000");
    VERIFY_PROPERTY_VALUE(prop_, "NONE");

    // Disable action[2] of LAUNCH
    EXPECT_TRUE(hm->EndHint("LAUNCH"));
    VERIFY_PROPERTY_VALUE("vendor.pwhal.enable.test", "1");
    EXPECT_TRUE(hm->DoHint("DISABLE_LAUNCH_ACT2"));
    std::this_thread::sleep_for(kSLEEP_TOLERANCE_MS);
    VERIFY_PROPERTY_VALUE("vendor.pwhal.enable.test", "0");
    EXPECT_TRUE(hm->DoHint("LAUNCH"));
    std::this_thread::sleep_for(kSLEEP_TOLERANCE_MS);
    VERIFY_PATH_VALUE(files_[0 + 2]->path, "1134000");
    // action[2] have no effect.
    VERIFY_PATH_VALUE(files_[1 + 2]->path, "384000");
    VERIFY_PROPERTY_VALUE(prop_, "HIGH");
    EXPECT_TRUE(hm->EndHint("LAUNCH"));
    EXPECT_TRUE(hm->EndHint("DISABLE_LAUNCH_ACT2"));

    // Mask LAUNCH and do LAUNCH
    EXPECT_TRUE(hm->DoHint("MASK_LAUNCH_MODE"));
    EXPECT_FALSE(hm->DoHint("LAUNCH"));  // should fail
    std::this_thread::sleep_for(kSLEEP_TOLERANCE_MS);
    VERIFY_PATH_VALUE(files_[0 + 2]->path, "384000");
    VERIFY_PATH_VALUE(files_[1 + 2]->path, "384000");
    VERIFY_PROPERTY_VALUE(prop_, "NONE");

    // UnMask LAUNCH and do LAUNCH
    EXPECT_TRUE(hm->EndHint("MASK_LAUNCH_MODE"));
    EXPECT_TRUE(hm->DoHint("LAUNCH"));
    std::this_thread::sleep_for(kSLEEP_TOLERANCE_MS);
    VERIFY_PATH_VALUE(files_[0 + 2]->path, "1134000");
    VERIFY_PATH_VALUE(files_[1 + 2]->path, "1512000");
    VERIFY_PROPERTY_VALUE(prop_, "HIGH");
    // END_LAUNCH_MODE should deactivate LAUNCH
    EXPECT_TRUE(hm->DoHint("END_LAUNCH_MODE"));
    std::this_thread::sleep_for(kSLEEP_TOLERANCE_MS);
    VERIFY_PATH_VALUE(files_[0 + 2]->path, "384000");
    VERIFY_PATH_VALUE(files_[1 + 2]->path, "384000");
    VERIFY_PROPERTY_VALUE(prop_, "NONE");
    EXPECT_TRUE(hm->EndHint("END_LAUNCH_MODE"));

    // DO_LAUNCH_MODE should activate LAUNCH
    EXPECT_TRUE(hm->DoHint("DO_LAUNCH_MODE"));
    std::this_thread::sleep_for(kSLEEP_TOLERANCE_MS);
    VERIFY_PATH_VALUE(files_[0 + 2]->path, "1134000");
    VERIFY_PATH_VALUE(files_[1 + 2]->path, "1512000");
    VERIFY_PROPERTY_VALUE(prop_, "HIGH");

    // Mask LAUNCH
    EXPECT_TRUE(hm->DoHint("MASK_LAUNCH_MODE"));
    EXPECT_FALSE(hm->IsHintEnabled("LAUNCH"));
    // Mask LAUNCH and INTERACTION
    EXPECT_TRUE(hm->DoHint("MASK_LAUNCH_INTERACTION_MODE"));
    EXPECT_FALSE(hm->IsHintEnabled("LAUNCH"));
    EXPECT_FALSE(hm->IsHintEnabled("INTERACTION"));
    // End Mask LAUNCH and INTERACTION
    EXPECT_TRUE(hm->EndHint("MASK_LAUNCH_INTERACTION_MODE"));
    EXPECT_FALSE(hm->IsHintEnabled("LAUNCH"));
    EXPECT_TRUE(hm->IsHintEnabled("INTERACTION"));
    // End Mask LAUNCH
    EXPECT_TRUE(hm->EndHint("MASK_LAUNCH_MODE"));
    EXPECT_TRUE(hm->IsHintEnabled("LAUNCH"));
}

// Test parsing AdpfConfig
TEST_F(HintManagerTest, ParseAdpfConfigsTest) {
    std::string json_doc = std::string(kJSON_ADPF);
    std::vector<std::shared_ptr<AdpfConfig>> adpfs = HintManager::ParseAdpfConfigs(json_doc);
    EXPECT_EQ(3u, adpfs.size());
    EXPECT_EQ("ADPF_DEFAULT", adpfs[0]->mName);
    EXPECT_EQ("ADPF_SF", adpfs[1]->mName);
    EXPECT_TRUE(adpfs[0]->mPidOn);
    EXPECT_FALSE(adpfs[1]->mPidOn);
    EXPECT_EQ(5.0, adpfs[0]->mPidPo);
    EXPECT_EQ(0.0, adpfs[1]->mPidPo);
    EXPECT_EQ(3.0, adpfs[0]->mPidPu);
    EXPECT_EQ(0.0, adpfs[1]->mPidPu);
    EXPECT_EQ(0.001, adpfs[0]->mPidI);
    EXPECT_EQ(0.0, adpfs[1]->mPidI);
    EXPECT_EQ(200LL, adpfs[0]->mPidIInit);
    EXPECT_EQ(0LL, adpfs[1]->mPidIInit);
    EXPECT_EQ(512LL, adpfs[0]->mPidIHigh);
    EXPECT_EQ(0LL, adpfs[1]->mPidIHigh);
    EXPECT_EQ(-120LL, adpfs[0]->mPidILow);
    EXPECT_EQ(0LL, adpfs[1]->mPidILow);
    EXPECT_EQ(500.0, adpfs[0]->mPidDo);
    EXPECT_EQ(0.0, adpfs[1]->mPidDo);
    EXPECT_EQ(500.0, adpfs[0]->mPidDo);
    EXPECT_EQ(0.0, adpfs[1]->mPidDo);
    EXPECT_EQ(1LLU, adpfs[0]->mSamplingWindowP);
    EXPECT_EQ(0LLU, adpfs[1]->mSamplingWindowP);
    EXPECT_EQ(0LLU, adpfs[0]->mSamplingWindowI);
    EXPECT_EQ(0LLU, adpfs[1]->mSamplingWindowI);
    EXPECT_EQ(1LLU, adpfs[0]->mSamplingWindowD);
    EXPECT_EQ(0LLU, adpfs[1]->mSamplingWindowD);
    EXPECT_TRUE(adpfs[0]->mUclampMinOn);
    EXPECT_TRUE(adpfs[1]->mUclampMinOn);
    EXPECT_EQ(100U, adpfs[0]->mUclampMinInit);
    EXPECT_EQ(200U, adpfs[0]->mUclampMinLoadUp);
    EXPECT_EQ(300U, adpfs[0]->mUclampMinLoadReset);
    EXPECT_EQ(200U, adpfs[1]->mUclampMinInit);
    EXPECT_EQ(384U, adpfs[0]->mUclampMinHigh);
    EXPECT_EQ(157U, adpfs[1]->mUclampMinHigh);
    EXPECT_EQ(157U, adpfs[1]->mUclampMinLoadUp);
    EXPECT_EQ(157U, adpfs[1]->mUclampMinLoadReset);
    EXPECT_EQ(0U, adpfs[0]->mUclampMinLow);
    EXPECT_EQ(157U, adpfs[1]->mUclampMinLow);
    EXPECT_EQ(166666660LL, adpfs[0]->mReportingRateLimitNs);
    EXPECT_EQ(83333330LL, adpfs[1]->mReportingRateLimitNs);
    EXPECT_EQ(1.0, adpfs[0]->mTargetTimeFactor);
    EXPECT_EQ(1.4, adpfs[1]->mTargetTimeFactor);
    EXPECT_EQ(10.0, adpfs[0]->mStaleTimeFactor);
    EXPECT_EQ(5.0, adpfs[1]->mStaleTimeFactor);
    EXPECT_TRUE(adpfs[0]->mHeuristicBoostOn.value());
    EXPECT_FALSE(adpfs[1]->mHeuristicBoostOn.has_value());
    EXPECT_EQ(4U, adpfs[0]->mHBoostModerateJankThreshold.value());
    EXPECT_FALSE(adpfs[1]->mHBoostModerateJankThreshold.has_value());
    EXPECT_EQ(4.0, adpfs[0]->mHBoostOffMaxAvgDurRatio.value());
    EXPECT_FALSE(adpfs[1]->mHBoostOffMaxAvgDurRatio.has_value());
    EXPECT_EQ(0.5, adpfs[0]->mHBoostSevereJankPidPu.value());
    EXPECT_FALSE(adpfs[1]->mHBoostSevereJankPidPu.has_value());
    EXPECT_EQ(2U, adpfs[0]->mHBoostSevereJankThreshold.value());
    EXPECT_FALSE(adpfs[1]->mHBoostSevereJankThreshold.has_value());
    EXPECT_EQ(480U, adpfs[0]->mHBoostUclampMinCeilingRange.value().first);
    EXPECT_EQ(800U, adpfs[0]->mHBoostUclampMinCeilingRange.value().second);
    EXPECT_FALSE(adpfs[1]->mHBoostUclampMinCeilingRange.has_value());
    EXPECT_EQ(200U, adpfs[0]->mHBoostUclampMinFloorRange.value().first);
    EXPECT_EQ(400U, adpfs[0]->mHBoostUclampMinFloorRange.value().second);
    EXPECT_FALSE(adpfs[1]->mHBoostUclampMinFloorRange.has_value());
    EXPECT_EQ(1.2, adpfs[0]->mJankCheckTimeFactor.value());
    EXPECT_FALSE(adpfs[1]->mJankCheckTimeFactor.has_value());
    EXPECT_EQ(25U, adpfs[0]->mLowFrameRateThreshold.value());
    EXPECT_FALSE(adpfs[1]->mLowFrameRateThreshold.has_value());
    EXPECT_EQ(50U, adpfs[0]->mMaxRecordsNum.value());
    EXPECT_FALSE(adpfs[1]->mMaxRecordsNum.has_value());
    EXPECT_TRUE(adpfs[0]->mHeuristicRampup.value());
    EXPECT_FALSE(adpfs[1]->mHeuristicRampup.has_value());
    EXPECT_EQ(1U, adpfs[0]->mDefaultRampupMult.value());
    EXPECT_FALSE(adpfs[1]->mDefaultRampupMult.has_value());
    EXPECT_EQ(4U, adpfs[0]->mHighRampupMult.value());
    EXPECT_FALSE(adpfs[1]->mHighRampupMult.has_value());
}

// Test parsing adpf configs with duplicate name
TEST_F(HintManagerTest, ParseAdpfConfigsDuplicateNameTest) {
    std::string json_doc = std::string(kJSON_ADPF);
    std::string from = "\"Name\": \"ADPF_DEFAULT\"";
    size_t start_pos = json_doc.find(from);
    json_doc.replace(start_pos, from.length(), "\"Name\": \"ADPF_SF\"");
    std::vector<std::shared_ptr<AdpfConfig>> adpfs = HintManager::ParseAdpfConfigs(json_doc);
    EXPECT_EQ(0u, adpfs.size());
}

// Test parsing adpf configs without PID_Po
TEST_F(HintManagerTest, ParseAdpfConfigsWithoutPIDPoTest) {
    std::string json_doc = std::string(kJSON_ADPF);
    std::string from = "\"PID_Po\": 0,";
    size_t start_pos = json_doc.find(from);
    json_doc.replace(start_pos, from.length(), "");
    std::vector<std::shared_ptr<AdpfConfig>> adpfs = HintManager::ParseAdpfConfigs(json_doc);
    EXPECT_EQ(0u, adpfs.size());
}

// Test parsing adpf configs with partially missing heuristic boost config
TEST_F(HintManagerTest, ParseAdpfConfigsWithBrokenHBoostConfig) {
    std::string json_doc = std::string(kJSON_ADPF);
    std::string from = "\"JankCheckTimeFactor\": 1.2";
    size_t start_pos = json_doc.find(from);
    json_doc.replace(start_pos, from.length(), "");
    std::vector<std::shared_ptr<AdpfConfig>> adpfs = HintManager::ParseAdpfConfigs(json_doc);
    EXPECT_EQ(0u, adpfs.size());
}

// Test parsing adpf configs with partially missing power efficiency config
TEST_F(HintManagerTest, ParseAdpfConfigsWithBrokenPowerEfficiencyConfig) {
    const std::string target = "\"UclampMin_Low\": 0,";

    std::string base_only = std::string(kJSON_ADPF);
    size_t pos = base_only.find(target);
    ASSERT_NE(std::string::npos, pos);
    base_only.replace(pos, target.length(),
                      target + "\n            \"UclampMax_EfficientBase\": 500,");
    EXPECT_EQ(0u, HintManager::ParseAdpfConfigs(base_only).size());

    std::string offset_only = std::string(kJSON_ADPF);
    pos = offset_only.find(target);
    ASSERT_NE(std::string::npos, pos);
    offset_only.replace(pos, target.length(),
                        target + "\n            \"UclampMax_EfficientOffset\": 100,");
    EXPECT_EQ(0u, HintManager::ParseAdpfConfigs(offset_only).size());

    std::string complete = std::string(kJSON_ADPF);
    pos = complete.find(target);
    ASSERT_NE(std::string::npos, pos);
    complete.replace(pos, target.length(),
                     target + "\n            \"UclampMax_EfficientBase\": 500,"
                              "\n            \"UclampMax_EfficientOffset\": 100,");
    std::vector<std::shared_ptr<AdpfConfig>> adpfs = HintManager::ParseAdpfConfigs(complete);
    ASSERT_FALSE(adpfs.empty());
    ASSERT_TRUE(adpfs[0]->mUclampMaxEfficientBase.has_value());
    ASSERT_TRUE(adpfs[0]->mUclampMaxEfficientOffset.has_value());
    EXPECT_EQ(500, adpfs[0]->mUclampMaxEfficientBase.value());
    EXPECT_EQ(100, adpfs[0]->mUclampMaxEfficientOffset.value());
}

// Test parsing adpf configs with partially missing heuristic rampup config
TEST_F(HintManagerTest, ParseAdpfConfigsWithBrokenRampupBoostConfig) {
    std::string json_doc = std::string(kJSON_ADPF);
    std::string from = "\"DefaultRampupMult\": 1";
    size_t start_pos = json_doc.find(from);
    json_doc.replace(start_pos, from.length(), "");
    std::vector<std::shared_ptr<AdpfConfig>> adpfs = HintManager::ParseAdpfConfigs(json_doc);
    EXPECT_EQ(0u, adpfs.size());
}

// Test hint/cancel/expire with json config
TEST_F(HintManagerTest, GetFromJSONAdpfConfigTest) {
    TemporaryFile json_file;
    ASSERT_TRUE(android::base::WriteStringToFile(kJSON_ADPF, json_file.path)) << strerror(errno);
    HintManager *hm = HintManager::GetFromJSON(json_file.path, false);
    EXPECT_NE(nullptr, hm);
    EXPECT_TRUE(hm->Start());
    EXPECT_TRUE(hm->IsRunning());

    // Get default Adpf Profile
    EXPECT_EQ("ADPF_DEFAULT", hm->GetAdpfProfile()->mName);
    EXPECT_EQ("ADPF_SF", hm->GetAdpfProfile("SURFACEFLINGER")->mName);

    // Set specific Adpf Profile
    EXPECT_FALSE(hm->SetAdpfProfile("OTHER", "NoSuchProfile"));
    // Test SF_PLAYING
    EXPECT_TRUE(hm->SetAdpfProfile("SURFACEFLINGER", "SF_VIDEO_30FPS"));
    EXPECT_EQ("SF_VIDEO_30FPS", hm->GetAdpfProfile("SURFACEFLINGER")->mName);
    // Test SF_RESET
    EXPECT_TRUE(hm->SetAdpfProfile("SURFACEFLINGER", "ADPF_SF"));
    EXPECT_EQ("ADPF_SF", hm->GetAdpfProfile("SURFACEFLINGER")->mName);
}

TEST_F(HintManagerTest, IsAdpfProfileSupported) {
    TemporaryFile json_file;
    ASSERT_TRUE(android::base::WriteStringToFile(kJSON_ADPF, json_file.path)) << strerror(errno);
    HintManager *hm = HintManager::GetFromJSON(json_file.path, false);
    EXPECT_NE(nullptr, hm);

    // Check if given AdpfProfile supported
    EXPECT_FALSE(hm->IsAdpfProfileSupported("NoSuchProfile"));
    EXPECT_TRUE(hm->IsAdpfProfileSupported("ADPF_DEFAULT"));
    EXPECT_TRUE(hm->IsAdpfProfileSupported("ADPF_SF"));
}

TEST_F(HintManagerTest, IsAdpfSupported) {
    TemporaryFile json_file;
    // Use json with AdpfConfig
    ASSERT_TRUE(android::base::WriteStringToFile(kJSON_ADPF, json_file.path)) << strerror(errno);
    HintManager *hm = HintManager::GetFromJSON(json_file.path, false);
    EXPECT_NE(nullptr, hm);
    EXPECT_TRUE(hm->IsAdpfSupported());

    // Use a json doc without AdpfConfig
    ASSERT_TRUE(android::base::WriteStringToFile(kJSON_RAW, json_file.path)) << strerror(errno);
    hm = HintManager::GetFromJSON(json_file.path, false);
    EXPECT_NE(nullptr, hm);
    EXPECT_FALSE(hm->IsAdpfSupported());
}

TEST_F(HintManagerTest, GetAdpfProfile) {
    TemporaryFile json_file;
    ASSERT_TRUE(android::base::WriteStringToFile(kJSON_ADPF, json_file.path)) << strerror(errno);
    HintManager *hm = HintManager::GetFromJSON(json_file.path, false);
    EXPECT_NE(nullptr, hm);
    EXPECT_EQ("ADPF_DEFAULT", hm->GetAdpfProfile()->mName);
    EXPECT_EQ("ADPF_DEFAULT", hm->GetAdpfProfile("OTHER")->mName);
    EXPECT_EQ("ADPF_DEFAULT", hm->GetAdpfProfile("HWUI")->mName);
    EXPECT_EQ("ADPF_DEFAULT", hm->GetAdpfProfile("APP")->mName);
    EXPECT_EQ("ADPF_DEFAULT", hm->GetAdpfProfile("GAME")->mName);
    EXPECT_EQ("ADPF_SF", hm->GetAdpfProfile("SURFACEFLINGER")->mName);
    EXPECT_EQ("ADPF_DEFAULT", hm->GetAdpfProfile("NoSuchTag")->mName);
}

TEST_F(HintManagerTest, SetAdpfProfile) {
    TemporaryFile json_file;
    ASSERT_TRUE(android::base::WriteStringToFile(kJSON_ADPF, json_file.path)) << strerror(errno);
    HintManager *hm = HintManager::GetFromJSON(json_file.path, false);
    EXPECT_NE(nullptr, hm);
    EXPECT_TRUE(hm->SetAdpfProfile("OTHER", "ADPF_DEFAULT"));
    EXPECT_FALSE(hm->SetAdpfProfile("OTHER", "NoSuchProfile"));
    EXPECT_FALSE(hm->SetAdpfProfile("NoSuchTag", "ADPF_DEFAULT"));
    EXPECT_TRUE(hm->SetAdpfProfile("OTHER", "ADPF_SF"));
    EXPECT_EQ("ADPF_DEFAULT", hm->GetAdpfProfile("ADPF_SF")->mName);
    EXPECT_TRUE(hm->SetAdpfProfile("OTHER", "SF_VIDEO_30FPS"));
    EXPECT_EQ("SF_VIDEO_30FPS", hm->GetAdpfProfile("OTHER")->mName);
}

TEST_F(HintManagerTest, DoHintForEventNode) {
    TemporaryFile json_file;
    ASSERT_TRUE(android::base::WriteStringToFile(kJSON_ADPF, json_file.path)) << strerror(errno);
    HintManager *hm = HintManager::GetFromJSON(json_file.path, false);
    EXPECT_NE(nullptr, hm);
    EXPECT_TRUE(hm->Start());
    EXPECT_TRUE(hm->IsRunning());
    EXPECT_EQ("ADPF_SF", hm->GetAdpfProfile("SURFACEFLINGER")->mName);
    hm->DoHint("SF_RESET");
    std::this_thread::sleep_for(kSLEEP_TOLERANCE_MS);
    EXPECT_EQ("ADPF_DEFAULT", hm->GetAdpfProfile("SURFACEFLINGER")->mName);
}

TEST_F(HintManagerTest, RegisterAdpfUpdateEventAndUnregister) {
    TemporaryFile json_file;
    ASSERT_TRUE(android::base::WriteStringToFile(kJSON_ADPF, json_file.path)) << strerror(errno);
    HintManager *hm = HintManager::GetFromJSON(json_file.path, false);
    EXPECT_NE(nullptr, hm);
    EXPECT_TRUE(hm->Start());
    EXPECT_TRUE(hm->IsRunning());
    int count = 0;
    std::string name;
    AdpfCallback callback = [&](std::shared_ptr<AdpfConfig> profile) {
        count++;
        name = profile->mName;
    };
    // the callback should be invoked by DoHint().
    hm->RegisterAdpfUpdateEvent("SURFACEFLINGER", &callback);
    hm->DoHint("SF_RESET");
    std::this_thread::sleep_for(kSLEEP_TOLERANCE_MS);
    EXPECT_EQ(1, count);
    EXPECT_EQ("ADPF_DEFAULT", name);

    // Unregister and DoHint('SF_PLAYING'). the callback shouldn't be called.
    hm->UnregisterAdpfUpdateEvent("SURFACEFLINGER", &callback);
    hm->EndHint("SF_RESET");
    hm->DoHint("SF_PLAYING");
    std::this_thread::sleep_for(kSLEEP_TOLERANCE_MS);
    EXPECT_EQ("ADPF_SF", hm->GetAdpfProfile("SURFACEFLINGER")->mName);
    EXPECT_EQ(1, count);
    EXPECT_EQ("ADPF_DEFAULT", name);
}

TEST_F(HintManagerTest, GetAdpfProfileFromDoHint) {
    TemporaryFile json_file;
    ASSERT_TRUE(android::base::WriteStringToFile(kJSON_ADPF, json_file.path)) << strerror(errno);
    HintManager *hm = HintManager::GetFromJSON(json_file.path, false);
    EXPECT_NE(nullptr, hm);
    // Check the default profile is at index:0.
    EXPECT_EQ("ADPF_DEFAULT", hm->GetAdpfProfileFromDoHint()->mName);
    // Make sure that SetAdpfProfile wouldn't impact GetAdpfProfileFromDoHint().
    EXPECT_TRUE(hm->SetAdpfProfile("OTHER", "ADPF_SF"));
    EXPECT_EQ("ADPF_SF", hm->GetAdpfProfile("OTHER")->mName);
    EXPECT_EQ("ADPF_DEFAULT", hm->GetAdpfProfileFromDoHint()->mName);
}

TEST_F(HintManagerTest, SetAdpfProfileFromDoHint) {
    TemporaryFile json_file;
    ASSERT_TRUE(android::base::WriteStringToFile(kJSON_ADPF, json_file.path)) << strerror(errno);
    HintManager *hm = HintManager::GetFromJSON(json_file.path, false);
    EXPECT_NE(nullptr, hm);
    // Check the default profile is at index:0.
    EXPECT_EQ("ADPF_DEFAULT", hm->GetAdpfProfile("OTHER")->mName);
    // Make sure that SetAdpfProfileFromDoHint wouldn't impact GetAdpfProfile().
    EXPECT_TRUE(hm->SetAdpfProfileFromDoHint("ADPF_SF"));
    EXPECT_EQ("ADPF_SF", hm->GetAdpfProfileFromDoHint()->mName);
    EXPECT_EQ("ADPF_DEFAULT", hm->GetAdpfProfile("OTHER")->mName);
}

TEST_F(HintManagerTest, GpuConfigSupport) {
    TemporaryFile json_file;
    ASSERT_TRUE(android::base::WriteStringToFile(kJSON_ADPF, json_file.path)) << strerror(errno);
    HintManager *hm = HintManager::GetFromJSON(json_file.path, false);
    ASSERT_TRUE(hm);

    EXPECT_THAT(hm->gpu_sysfs_config_path(), Optional(Eq("/sys/devices/platform/123.abc")));
    ASSERT_TRUE(hm->SetAdpfProfile("OTHER", "ADPF_DEFAULT"));
    auto profile = hm->GetAdpfProfile();
    EXPECT_THAT(profile->mGpuBoostOn, Optional(true));
    EXPECT_THAT(profile->mGpuBoostCapacityMax, Optional(325000));
    EXPECT_EQ(profile->mGpuCapacityLoadUpHeadroom, 1000);

    ASSERT_TRUE(hm->SetAdpfProfile("OTHER", "ADPF_SF"));
    profile = hm->GetAdpfProfile();
    EXPECT_FALSE(profile->mGpuBoostOn);
    EXPECT_FALSE(profile->mGpuBoostCapacityMax);
    EXPECT_EQ(profile->mGpuCapacityLoadUpHeadroom, 0);
}

TEST_F(HintManagerTest, OtherConfigs) {
    // With other configurations
    TemporaryFile json_file;
    ASSERT_TRUE(android::base::WriteStringToFile(kJSON_ADPF, json_file.path)) << strerror(errno);
    HintManager *hm = HintManager::GetFromJSON(json_file.path, false);
    ASSERT_TRUE(hm);

    auto other_configs = hm->GetOtherConfigs();
    EXPECT_EQ(other_configs.GPUSysfsPath, "/sys/devices/platform/123.abc");
    EXPECT_TRUE(other_configs.enableMetricCollection);
    EXPECT_EQ(other_configs.maxNumOfCachedSessionMetrics, 100);
    EXPECT_TRUE(other_configs.enableSFPreferHighCap);

    // Without other configurations
    ASSERT_TRUE(android::base::WriteStringToFile(kJSON_RAW, json_file.path)) << strerror(errno);
    hm = HintManager::GetFromJSON(json_file.path, false);
    ASSERT_TRUE(hm);

    other_configs = hm->GetOtherConfigs();
    EXPECT_EQ(other_configs.GPUSysfsPath, std::nullopt);
    EXPECT_EQ(other_configs.enableMetricCollection, std::nullopt);
    EXPECT_EQ(other_configs.maxNumOfCachedSessionMetrics, std::nullopt);
    EXPECT_FALSE(other_configs.enableSFPreferHighCap);
}

TEST_F(HintManagerTest, EnableFlag) {
    TemporaryFile json_file;
    ASSERT_TRUE(android::base::WriteStringToFile(kJSON_RAW, json_file.path)) << strerror(errno);
    HintManager *hm = HintManager::GetFromJSON(json_file.path, true);
    FlagProvider::GetInstance().ClearOverrides();
    EXPECT_TRUE(hm->IsRunning());

    // If there is an enable flag, but it is off, do nothing
    FlagProvider::GetInstance().OverrideValue(powerhal::flags::test_flag, false);
    hm->DoHint("ENABLE_FLAG_ACTION");
    std::this_thread::sleep_for(200ms);
    VERIFY_PROPERTY_VALUE_NE(prop_, "LOW");

    // If there is an enable flag, and it is on, the hint should work
    FlagProvider::GetInstance().OverrideValue(powerhal::flags::test_flag, true);
    hm->DoHint("ENABLE_FLAG_ACTION");
    std::this_thread::sleep_for(200ms);
    VERIFY_PROPERTY_VALUE(prop_, "LOW");
}

TEST_F(HintManagerTest, DisableFlag) {
    TemporaryFile json_file;
    ASSERT_TRUE(android::base::WriteStringToFile(kJSON_RAW, json_file.path)) << strerror(errno);
    HintManager *hm = HintManager::GetFromJSON(json_file.path, true);
    FlagProvider::GetInstance().ClearOverrides();
    EXPECT_TRUE(hm->IsRunning());

    // If there is a disable flag, and it is on, do nothing
    FlagProvider::GetInstance().OverrideValue(powerhal::flags::test_flag, true);
    hm->DoHint("DISABLE_FLAG_ACTION");
    std::this_thread::sleep_for(200ms);
    VERIFY_PROPERTY_VALUE_NE(prop_, "LOW");

    // If there is a disable flag, but it is off, the hint should work
    FlagProvider::GetInstance().OverrideValue(powerhal::flags::test_flag, false);
    hm->DoHint("DISABLE_FLAG_ACTION");
    std::this_thread::sleep_for(200ms);
    VERIFY_PROPERTY_VALUE(prop_, "LOW");
}

}  // namespace perfmgr
}  // namespace android
