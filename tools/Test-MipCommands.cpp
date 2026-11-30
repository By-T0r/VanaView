#include "../src/VanaView.cpp"

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x); std::exit(1); } } while (0)

struct MipCommandTest {
    static void verify_legacy_copy(const char* path) {
        auto plugin=std::make_unique<VanaView>();
        strcpy_s(plugin->m_configPath,path);
        CHECK(GetPrivateProfileIntA("general","version",0,path)==9);
        plugin->load_config();
        CHECK(plugin->m_useZoneProfiles);
        char sections[32768]{};
        DWORD used=GetPrivateProfileSectionNamesA(sections,sizeof(sections),path);
        CHECK(used>0 && used<sizeof(sections)-2);
        int tested=0;
        for (const char* name=sections; *name; name+=std::strlen(name)+1) {
            unsigned id=0;
            if (std::sscanf(name,"zone.%u",&id)!=1 || id==0 || id>65535) continue;
            plugin->m_currentZoneId=static_cast<uint16_t>(id);
            auto defaults=plugin->profile_draft(true,true);
            plugin->load_active_profile();
            const auto actual=plugin->current_settings();
            CHECK(actual.range==defaults.range && actual.distance==defaults.distance);
            CHECK(actual.fill==defaults.fill && actual.smallScenery==defaults.smallScenery && actual.farCopies==defaults.farCopies);
            CHECK(actual.ground==(GetPrivateProfileIntA(name,"ground_mipmaps",defaults.ground,path)!=0));
            CHECK(actual.foliage==(GetPrivateProfileIntA(name,"foliage_mipmaps",defaults.foliage,path)!=0));
            CHECK(actual.fog==plugin->parse_fog_mode(GetPrivateProfileIntA(name,"fog_mode",int(defaults.fog),path)));
            plugin->save_config();
            plugin->load_active_profile();
            const auto reloaded=plugin->current_settings();
            CHECK(actual.range==reloaded.range && actual.distance==reloaded.distance);
            CHECK(actual.fill==reloaded.fill && actual.smallScenery==reloaded.smallScenery && actual.farCopies==reloaded.farCopies);
            CHECK(actual.ground==reloaded.ground && actual.foliage==reloaded.foliage && actual.fog==reloaded.fog);
            ++tested;
        }
        CHECK(tested>0);
        std::printf("PASS: migrated and reloaded %d legacy zone sections on a temporary copy.\n",tested);
    }

    static void horizon_profile(const char* fixture) {
        std::ifstream file(fixture,std::ios::binary);
        std::vector<uint8_t> sample(std::istreambuf_iterator<char>{file},{});
        CHECK(sample.size() >= shadows::phoenix.fullRange + sizeof(DWORD));
        constexpr DWORD size=0xbdf000;
        auto* image=static_cast<uint8_t*>(VirtualAlloc(nullptr,size,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));
        CHECK(image);
        // Supply mapped PE section metadata; the routines below move independently.
        std::memcpy(image,sample.data(),0x400);
        std::memcpy(image+0x182522,sample.data()+0x183df2,64);
        auto plugin=std::make_unique<VanaView>();
        plugin->m_horizon=true;
        plugin->m_ffxiMainBase=reinterpret_cast<uintptr_t>(image);
        plugin->m_ffxiMainSize=size;
        constexpr DWORD terrainStart = 0x17c2a8, shift = 0x18d0, span = 0x700;
        auto* terrain = image + terrainStart - shift;
        std::memcpy(terrain,sample.data()+terrainStart,span);
        constexpr DWORD scaler = 0x187a3c;
        std::memcpy(image+scaler-0x200,sample.data()+0x18930c-0x200,0x213);
        auto* world = reinterpret_cast<float*>(image+0x456ab8);
        auto* entity = reinterpret_cast<float*>(image+0x456aa8);
        *world=1.0f;
        *entity=2.0f;
        std::memcpy(image+scaler+7,&world,4);
        std::memcpy(image+scaler+15,&entity,4);
        std::memcpy(image+0x17a675,sample.data()+0x17bf45,0x78);
        constexpr DWORD caller=0x17a688;
        const int32_t relative=scaler-0x5c-caller;
        std::memcpy(image+caller-4,&relative,4);
        std::memcpy(image+0x17b299,sample.data()+0x17cb69,0x60);
        std::memcpy(image+0x17c70e,sample.data()+0x17dfde,0x60);
        constexpr DWORD actor=0xcbeb9-0x179;
        std::memcpy(image+actor,sample.data()+0xcc000,0x18d);
        auto operand=[&](DWORD at,DWORD rva) {
            DWORD address=reinterpret_cast<DWORD>(image)+rva;
            std::memcpy(image+at,&address,4);
        };
        operand(actor+2,shadows::phoenix.setting);
        for(auto at:{actor+0xb,actor+0x126}) operand(at,shadows::phoenix.distance);
        for(auto at:{actor+0x120,actor+0x189}) operand(at,shadows::phoenix.mode);
        constexpr DWORD routine = 0x33c58;
        std::memcpy(image+routine,sample.data()+0x33e48,0x54);
        operand(routine+2,shadows::phoenix.distance);
        operand(routine+8,shadows::phoenix.nativeRange);
        std::memcpy(image+shadows::phoenix.nativeRange,sample.data()+shadows::phoenix.nativeRange,4);
        std::memcpy(image+0x343fdc,sample.data()+shadows::phoenix.fullRange,4);
        for (DWORD next : {0x33u,0x51u}) {
            const DWORD relative = shadows::read<DWORD>(image+routine+next-4);
            std::memcpy(image+routine+next+relative,sample.data()+0x33e48+next+relative,24);
        }
        CHECK(plugin->resolve_features(image));
        CHECK(plugin->object_range_site()==reinterpret_cast<uintptr_t>(image)+caller);
        plugin->m_shadows.simple=true;
        plugin->m_shadows.requested=shadows::TerrainRange::Full;
        CHECK(plugin->m_shadows.sync(image));
        CHECK(shadows::read<DWORD>(image+routine+8)==reinterpret_cast<DWORD>(image+0x343fdc));
        CHECK(plugin->m_shadows.reset(image));
        CHECK(shadows::read<DWORD>(image+routine+8)==reinterpret_cast<DWORD>(image+shadows::phoenix.nativeRange));

        // Exercise the same profile application and comparison paths as the settings panel.
        plugin->m_shadows.requested=shadows::TerrainRange::Native;
        plugin->m_currentZoneId=102;
        plugin->m_propRange=2;
        plugin->m_drawDistance=slider_to_draw_distance(16);
        plugin->m_fogMode=VanaView::FogMode::Game;
        plugin->m_terrainGroupsEnabled=true;
        plugin->m_lodMode=VanaView::LodMode::High;
        plugin->apply_loaded_profile(false);
        CHECK(plugin->m_fillList.patched && plugin->m_terrainRangePatch.patched && plugin->m_lodPatchSites[0].patched);
        CHECK(*world==plugin->m_drawDistance && *entity==*world);
        CHECK(FogDistanceScale::enabled && FogDistanceScale::placementEnabled);
        CHECK(plugin->set_effects_enabled(false) && *world==1 && *entity==2);
        CHECK(!FogDistanceScale::enabled && !FogDistanceScale::placementEnabled);
        CHECK(plugin->set_effects_enabled(true) && FogDistanceScale::placementEnabled);
        CHECK(*world==plugin->m_drawDistance && *entity==*world);
        CHECK(plugin->set_effects_enabled(false));
        CHECK(restore_patch(plugin->m_fillNode) && restore_patch(plugin->m_fillList));
        CHECK(restore_patch(plugin->m_fogScaleWorld) && restore_patch(plugin->m_fogScaleEntity));
        // A second valid cap must be rejected even if every other site is unique.
        std::memcpy(image+0x2100,image+0x182522,64);
        CHECK(!plugin->resolve_features(image));
        std::memset(image+0x2100,0,64);
        image[caller-4]^=1;
        CHECK(!plugin->resolve_features(image));
        CHECK(VirtualFree(image,0,MEM_RELEASE));
        std::puts("PASS: Horizon profile, independent placement range, shadows, comparison and restoration.");
    }
    static void presets(const char* path) {
        auto plugin=std::make_unique<VanaView>();
        strcpy_s(plugin->m_configPath,path);
        plugin->load_config();
        CHECK(plugin->m_useZoneProfiles && plugin->m_scenery.reuseDrawQueries);
        // Make inherited switches observable in each group.
        CHECK(WritePrivateProfileStringA("terrain_groups","supplemental_fill","0",path));
        CHECK(WritePrivateProfileStringA("terrain_groups","size_filter","1",path));
        CHECK(WritePrivateProfileStringA("terrain_groups","far_copies","1",path));
        struct Expected { uint16_t zone; int distance; float range; bool fill, smallScenery, farCopies; };
        const Expected cases[]={{102,16,2,true,true,true}, {121,5,2,true,false,true},
                {123,5,2,true,false,true}, {25,12,3,true,true,true}, {48,1,2,true,true,true},
                {98,5,2,true,true,false}, {132,17,1.5f,true,true,true},
                {257,1,3,false,false,true}, {288,1,3,false,false,true}, {600,1,3,false,false,true}};
        for (const auto& row : cases) {
            plugin->m_currentZoneId=row.zone;
            plugin->load_active_profile();
            const auto d=plugin->current_settings();
            CHECK(std::lround(draw_distance_to_slider(d.distance))==row.distance && d.range==row.range);
            CHECK(d.fill==row.fill && d.smallScenery==row.smallScenery && d.farCopies==row.farCopies);
        }
        // A saved global filter and an explicit zone override retain opposite visual choices.
        CHECK(WritePrivateProfileStringA("terrain_groups","size_filter","0",path));
        plugin->m_currentZoneId=257;
        plugin->load_active_profile();
        CHECK(plugin->current_settings().smallScenery);
        CHECK(WritePrivateProfileStringA("zone.257","preset_version","1",path));
        CHECK(WritePrivateProfileStringA("zone.257","size_filter","1",path));
        CHECK(WritePrivateProfileStringA("zone.257","object_range","1.25",path));
        plugin->load_active_profile();
        CHECK(!plugin->current_settings().smallScenery && plugin->m_propRange==1.25f);
        plugin->save_config();
        plugin->load_active_profile();
        CHECK(!plugin->current_settings().smallScenery && plugin->m_propRange==1.25f);
        CHECK(WritePrivateProfileStringA("terrain_groups","size_filter","1",path));
        // Original maps enable all three options even with the global terrain switches off.
        CHECK(WritePrivateProfileStringA("terrain_groups","enabled","0",path));
        CHECK(WritePrivateProfileStringA("terrain_groups","far_copies","0",path));
        for (auto id : {102,108,230}) {
            plugin->m_currentZoneId=static_cast<uint16_t>(id);
            plugin->load_active_profile();
            const auto d=plugin->current_settings();
            CHECK(d.terrain && d.fill && d.farCopies && d.smallScenery);
        }
        plugin->m_currentZoneId=48;
        plugin->load_active_profile();
        CHECK(!plugin->current_settings().terrain && !plugin->current_settings().farCopies);
        // Exercise an old global-only save and a legacy zone first visited after migration.
        CHECK(WritePrivateProfileStringA("general","use_zone_profiles","0",path));
        CHECK(WritePrivateProfileStringA("general","version","9",path));
        CHECK(WritePrivateProfileStringA("props","range","100",path));
        CHECK(WritePrivateProfileStringA("draw","distance","100",path));
        CHECK(WritePrivateProfileStringA("zone.123","object_range","100",path));
        CHECK(WritePrivateProfileStringA("zone.123","distance","100",path));
        CHECK(WritePrivateProfileStringA("zone.123","foliage_mipmaps","0",path));
        plugin->m_currentZoneId=0;
        plugin->load_config();
        CHECK(plugin->m_useZoneProfiles && plugin->m_propRange==10);
        CHECK(std::lround(draw_distance_to_slider(plugin->m_drawDistance))==40);
        plugin->m_currentZoneId=123;
        plugin->load_active_profile();
        CHECK(plugin->m_propRange==2 && !plugin->m_scenery.foliageEnabled);
        CHECK(std::lround(draw_distance_to_slider(plugin->m_drawDistance))==5);
        plugin->m_propRange=10.0f;
        plugin->m_fillEnabled=false;
        terrainfill::includeSmallScenery=true;
        terrainfill::includeFarCopies=false;
        plugin->save_config();
        plugin->load_config();
        CHECK(plugin->m_propRange==10.0f && !plugin->m_fillEnabled && !terrainfill::includeFarCopies && terrainfill::includeSmallScenery);
        const auto restore=plugin->profile_draft(true,true);
        CHECK(restore.terrain && restore.fill && !restore.smallScenery && restore.farCopies && restore.range==2 && restore.foliage);
        CHECK(std::lround(draw_distance_to_slider(restore.distance))==5);
        plugin->assign_settings(restore);
        plugin->save_config();
        CHECK(!plugin->profile_section_exists("zone.123"));
        plugin->load_config();
        CHECK(plugin->m_terrainGroupsEnabled && plugin->m_fillEnabled && !terrainfill::includeSmallScenery && terrainfill::includeFarCopies && plugin->m_propRange==2);
        CHECK(plugin->read_profile_float("props","range",0)==10);
        plugin->set_zone_profiles_enabled(false);
        plugin->load_config();
        CHECK(!plugin->m_useZoneProfiles && !plugin->m_fillEnabled && plugin->m_propRange==10);
        CHECK(DeleteFileA(path));
    }

    static void run(const char* path) {
        auto plugin=std::make_unique<VanaView>();
        plugin->m_terrainGroupZoneId=123;
        plugin->m_terrainGroupsEnabled=true;
        plugin->m_fillEnabled=false;
        plugin->publish_terrain_group_policy();
        CHECK(g_terrainGroupPolicy==123);
        plugin->m_fillEnabled=true;
        plugin->publish_terrain_group_policy();
        CHECK(g_terrainGroupPolicy==(0x10000 | 123));
        plugin->m_terrainGroupZoneId=0;
        plugin->publish_terrain_group_policy();
        // Model Ashita's documented priority ordering and stop-on-handled dispatch.
        // Both load orders must block the Lua callback, including injected commands.
        CHECK(plugin->GetPriority() < 0);
        for (bool addonLoadedFirst : {false, true}) {
            for (bool injected : {false, true}) {
                for (const char* text : {"/drawdistance setworld 20", "/drawdistance setmob 20",
                    "/drawdistance", "/drawdistance help", "  /DRAWDISTANCE\tsete 2",
                    "/addon load drawdistance", "/addon reload drawdistance",
                    "/ADDON LOAD \"DrawDistance\"", "/addon load drawdistance.lua",
                    "/addon load \"drawdistance/drawdistance.lua\""}) {
                    struct Handler { int priority; bool vanaview; };
                    std::array<Handler,2> handlers{{{plugin->GetPriority(),true},{0,false}}};
                    if (addonLoadedFirst) std::swap(handlers[0],handlers[1]);
                    std::stable_sort(handlers.begin(),handlers.end(),[](auto a,auto b){return a.priority<b.priority;});
                    bool addonCalled=false, blocked=false;
                    for (auto handler : handlers) {
                        if (handler.vanaview) blocked=plugin->HandleCommand(0,text,injected);
                        else addonCalled=true;
                        if (blocked) break;
                    }
                    CHECK(blocked && !addonCalled);
                }
            }
        }
        CHECK(plugin->HandleCommand(0,(std::string("/addon load ")+std::string(700,' ')+"drawdistance").c_str(),true));
        CHECK(!plugin->HandleCommand(0,nullptr,false));
        for (const char* text : {"", "/distance", "/drawdistance2 setworld 20",
            "/addon load distance", "/addon reload distance", "/addon unload drawdistance",
            "/addon list", "/addon load drawdistance-extra", "/echo drawdistance", "/load portfix"})
            CHECK(!plugin->HandleCommand(0,text,false));
        // Blocking never captures or writes the shared client distance values.
        CHECK(!plugin->m_originalDrawCaptured && !plugin->m_worldDistanceAddress && !plugin->m_entityDistanceAddress);
        // Exercise the same writer as the menu, including before the second Present.
        const std::filesystem::path folder = std::string(path) + "-reports";
        using namespace std::chrono_literals;
        const auto firstClick = VanaView::FrameClock::now();
        const auto empty = plugin->save_diagnostic_report(folder, firstClick);
        CHECK(std::filesystem::file_size(empty) > 0);
        const auto nextClick = plugin->m_nextReportTime;
        CHECK(nextClick >= firstClick + 2s && nextClick <= VanaView::FrameClock::now() + 2s);
        CHECK(plugin->save_diagnostic_report(folder, firstClick).empty());
        CHECK(plugin->save_diagnostic_report(folder, nextClick - 1ms).empty());
        CHECK(plugin->m_nextReportTime == nextClick && plugin->m_reportNumber == 1);
        auto now = VanaView::FrameClock::time_point{} + std::chrono::seconds(1);
        plugin->remember_frame(now, 1);
        plugin->m_drawDistance = 4.60f; // Between slider steps 19 and 20, closer to 20.
        // After wraparound: 450 samples at 20 ms, 449 at 40 ms and one at 90 ms.
        for (int i = 0; i < 901; ++i) {
            int interval = i <= 450 ? 20 : 40;
            if (i == 900) interval = 90;
            now += std::chrono::milliseconds(interval);
            plugin->remember_frame(now, i ? 2 : 1);
        }
        // A write failure at expiry must allow an immediate retry.
        bool failed = false;
        try { plugin->save_diagnostic_report(empty, nextClick); }
        catch (const std::filesystem::filesystem_error&) { failed = true; }
        CHECK(failed && plugin->m_nextReportTime == nextClick);
        const auto report = plugin->save_diagnostic_report(folder, nextClick);
        CHECK(report != empty);
        std::ifstream in(report);
        const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        CHECK(text.find("VanaView 2.16 diagnostic report") != std::string::npos);
        CHECK(text.find("pauses): 900") != std::string::npos);
        CHECK(text.find("\nDraw distance: 20  Object range: ") != std::string::npos);
        CHECK(text.find("Median/p99/max (ms): 30.00 / 40.00 / 90.00") != std::string::npos);
        CHECK(text.find("\n1,20.00") == std::string::npos && text.ends_with("2,90.00\n"));
        in.close();
        CHECK(std::filesystem::remove(report) && std::filesystem::remove(empty));
        CHECK(std::filesystem::remove(folder));
        strcpy_s(plugin->m_configPath,path);
        auto verify=[&](bool ground, bool foliage) {
            CHECK(plugin->m_scenery.groundEnabled==ground);
            CHECK(plugin->m_scenery.foliageEnabled==foliage);
        };
        auto command=[&](const std::string& text) {
            CHECK(plugin->HandleCommand(0,text.c_str(),false));
        };
        plugin->load_config();
        CHECK(!plugin->m_shadows.simple && plugin->m_shadows.requested==shadows::TerrainRange::Full);
        plugin->m_shadows.simple=false;
        plugin->m_shadows.requested=shadows::TerrainRange::Native;
        plugin->save_shadow_settings();
        plugin->m_shadows.simple=true;
        plugin->m_shadows.requested=shadows::TerrainRange::Full;
        plugin->load_config();
        CHECK(!plugin->m_shadows.simple && plugin->m_shadows.requested==shadows::TerrainRange::Native);
        float world=1.0f, entity=1.25f;
        plugin->m_worldDistanceAddress=reinterpret_cast<uintptr_t>(&world);
        plugin->m_entityDistanceAddress=reinterpret_cast<uintptr_t>(&entity);
        plugin->m_drawDistance=4.646f;
        plugin->m_fogMode=VanaView::FogMode::DistanceLinked;
        plugin->schedule_zone_distance();
        plugin->finish_zone_distance(false,0);
        CHECK(world==1.0f && entity==1.25f && !plugin->m_originalDrawCaptured);
        plugin->finish_zone_distance(true,500);
        CHECK(!plugin->m_zoneDistancePending && world==4.646f && entity==4.646f);
        CHECK(plugin->restore_draw_distances() && world==1.0f && entity==1.25f);
        plugin->finish_zone_distance(true,1000);
        CHECK(world==1.0f && entity==1.25f);
        // Comparison bypass preserves settings and drafts; all draw entry points pass through.
        plugin->set_zone_profiles_enabled(false); // Isolate comparison from zone-specific view settings.
        const auto beforeComparison=plugin->current_settings();
        plugin->m_terrainGroupsEnabled=false;
        plugin->m_lodMode=VanaView::LodMode::Off;
        plugin->m_propRange=1.0f;
        plugin->m_uiDraft=plugin->current_settings();
        plugin->m_uiDraft->distance=3.0f;
        const auto comparisonSettings=plugin->current_settings();
        CHECK(plugin->set_effects_enabled(false));
        CHECK(!plugin->m_effectsEnabled && plugin->current_settings()==comparisonSettings && plugin->draft_pending());
        CHECK(world==1.0f && entity==1.25f);
        CHECK(!plugin->Direct3DDrawPrimitive(D3DPT_TRIANGLELIST,0,1));
        CHECK(!plugin->Direct3DDrawIndexedPrimitive(D3DPT_TRIANGLELIST,0,3,0,1));
        CHECK(!plugin->Direct3DDrawPrimitiveUP(D3DPT_TRIANGLELIST,1,nullptr,0));
        CHECK(!plugin->Direct3DDrawIndexedPrimitiveUP(D3DPT_TRIANGLELIST,0,3,1,nullptr,D3DFMT_INDEX16,nullptr,0));
        plugin->m_terrainGroupZoneId=102;
        plugin->publish_terrain_group_policy();
        CHECK(!(g_terrainGroupPolicy & 0x10000));
        plugin->schedule_zone_distance();
        plugin->finish_zone_distance(true,1500);
        CHECK(world==1.0f && entity==1.25f);
        plugin->Direct3DBeginScene(true);
        CHECK(plugin->m_coverageRequests.empty());
        plugin->toggle_effects_from_ui(10000);
        CHECK(plugin->comparison_wait_seconds(10000)==3);
        CHECK(plugin->comparison_wait_seconds(12001)==1);
        plugin->toggle_effects_from_ui(12999);
        CHECK(plugin->m_effectsEnabled);
        CHECK(plugin->comparison_wait_seconds(13000)==0);
        CHECK(plugin->m_coverageRequests.empty());
        CHECK(plugin->m_effectsEnabled && plugin->current_settings()==comparisonSettings && plugin->draft_pending());
        CHECK(world==plugin->m_drawDistance && entity==plugin->m_drawDistance);
        CHECK(plugin->set_effects_enabled(false));
        plugin->update_zone_profile(101);
        CHECK(!plugin->m_effectsEnabled && world==1.0f && entity==1.25f);
        CHECK(plugin->set_effects_enabled(true));
        CHECK(plugin->m_coverageRequests.empty());
        plugin->m_currentZoneId=0;
        plugin->assign_settings(beforeComparison);
        plugin->m_uiDraft.reset();
        verify(true,true);
        CHECK(WritePrivateProfileStringA("mipmaps","enabled","0",path));
        CHECK(WritePrivateProfileStringA("mipmaps","ground",nullptr,path));
        CHECK(WritePrivateProfileStringA("mipmaps","foliage",nullptr,path));
        plugin->load_config();
        verify(false,false);
        plugin->m_windowOpen=false;
        command("/VANAVIEW");
        CHECK(plugin->m_windowOpen);
        plugin->m_uiDraft=plugin->current_settings();
        plugin->m_uiDraft->range=3.9f;
        for (const char* input : {"/vv help", "/vv status", "/vv reset", "/vv mip off",
                                  "/vv mip on extra", "/vv mip status", "/vv mip", "/vv bogus"}) {
            command(input);
            plugin->process_mip_command();
            CHECK(plugin->draft_pending());
            verify(false,false);
        }
        command("/vv");
        CHECK(!plugin->m_windowOpen && !plugin->m_uiDraft);
        command("/vv mip on");
        plugin->process_mip_command();
        verify(true,true);
        command("/vv mip off");
        plugin->process_mip_command();
        verify(false,false);
        const auto packetFlag=static_cast<uint32_t>(Ashita::PluginFlags::UsePackets);
        CHECK(!(plugin->GetFlags() & packetFlag));
        command("/vv coverage trace");
        CHECK(plugin->m_coverageRequests.empty());
        command("/vv coverage on extra");
        CHECK(plugin->m_coverageRequests.empty());
        plugin->load_config();
        verify(false,false);

        // Persist distinct Terrain profiles, inherit globals for old/missing zones,
        // and never leak a zone edit back into the global defaults.
        plugin->m_fillList.patched=true; // No client hook needed for INI/policy tests.
        plugin->m_terrainRangePatch.patched=true;
        plugin->set_zone_profiles_enabled(false);
        plugin->m_propRange=1.5f;
        plugin->m_terrainGroupsEnabled=true;
        plugin->m_scenery.groundEnabled=true;
        plugin->m_scenery.foliageEnabled=false;
        plugin->save_global_profile();
        plugin->m_currentZoneId=102;
        plugin->set_zone_profiles_enabled(true);
        verify(true,false);
        CHECK(plugin->m_terrainGroupsEnabled && !plugin->m_activeZoneHasProfile);
        CHECK(plugin->set_terrain_groups_enabled(false));
        plugin->m_lodMode=VanaView::LodMode::Off;
        plugin->m_fogMode=VanaView::FogMode::Game;
        plugin->save_prop_range(2.0f);
        command("/vv mip off");
        plugin->process_mip_command();
        CHECK(GetPrivateProfileIntA("zone.102","terrain_extension",9,path)==0);
        CHECK(GetPrivateProfileIntA("zone.102","ground_mipmaps",9,path)==0);
        CHECK(GetPrivateProfileIntA("terrain_groups","enabled",9,path)==1);
        CHECK(GetPrivateProfileIntA("mipmaps","ground",9,path)==1);
        plugin->update_zone_profile(103);
        verify(true,false);
        CHECK(plugin->m_propRange==2 && g_propRangeScaleSquared==4);
        CHECK(plugin->read_profile_float("props","range",0)==1.5f);
        CHECK(plugin->m_terrainGroupsEnabled && !plugin->m_activeZoneHasProfile);
        plugin->save_prop_range(3.0f);
        CHECK(plugin->m_mipStartupPending);
        plugin->m_uiDraft=plugin->current_settings();
        plugin->m_uiDraft->foliage=true;
        CHECK(plugin->apply_ui_draft());
        plugin->discard_ui_preview();
        plugin->update_zone_profile(102);
        verify(false,false);
        CHECK(plugin->m_propRange==2.0f && g_propRangeScaleSquared==4.0f);
        CHECK(plugin->m_lodMode==VanaView::LodMode::Off && plugin->m_fogMode==VanaView::FogMode::Game);
        CHECK(!plugin->m_terrainGroupsEnabled);
        plugin->update_zone_profile(103);
        verify(true,true);
        CHECK(plugin->m_propRange==3.0f && g_propRangeScaleSquared==9.0f);
        CHECK(plugin->m_terrainGroupsEnabled);
        CHECK(WritePrivateProfileStringA("zone.104","distance","3",path));
        plugin->update_zone_profile(104);
        verify(true,false); // Old profile has no Terrain keys.
        CHECK(plugin->m_propRange==2);
        CHECK(plugin->m_terrainGroupsEnabled);
        CHECK(WritePrivateProfileStringA("terrain_groups_excluded","105","1",path));
        plugin->update_zone_profile(105);
        CHECK(plugin->m_terrainGroupZoneExcluded && !(g_terrainGroupPolicy & 0x10000));
        plugin->update_zone_profile(103);
        CHECK(!plugin->m_terrainGroupZoneExcluded && (g_terrainGroupPolicy & 0x10000));
        plugin->set_zone_profiles_enabled(false);
        verify(true,false);
        CHECK(plugin->m_propRange==1.5f && g_propRangeScaleSquared==2.25f);
        CHECK(plugin->m_terrainGroupsEnabled);
        plugin->set_zone_profiles_enabled(true);
        verify(true,true);
        plugin->load_config();
        plugin->load_active_profile();
        verify(true,true); // Reload also recovers the active zone.
        CHECK(plugin->m_propRange==3.0f);
        CHECK(plugin->clear_current_zone_profile());
        CHECK(!plugin->m_activeZoneHasProfile && !plugin->profile_section_exists("zone.103"));
        verify(true,false);
        CHECK(plugin->m_propRange==2 && g_propRangeScaleSquared==4);
        CHECK(plugin->profile_section_exists("zone.102"));
        plugin->update_zone_profile(102);
        CHECK(plugin->m_propRange==2.0f);
        plugin->update_zone_profile(103);
        CHECK(!plugin->m_activeZoneHasProfile && plugin->m_propRange==2);
        plugin->save_prop_range(2.5f);
        CHECK(plugin->m_activeZoneHasProfile);
        plugin->save_prop_range(2);
        CHECK(!plugin->m_activeZoneHasProfile && !plugin->profile_section_exists("zone.103"));
        plugin->set_zone_profiles_enabled(false);
        CHECK(!plugin->profile_section_exists("zone.103"));
        plugin->set_zone_profiles_enabled(true);
        plugin->save_prop_range(2.5f);
        CHECK(plugin->m_activeZoneHasProfile && plugin->profile_section_exists("zone.103"));
        plugin->m_uiDraft=plugin->current_settings();
        plugin->m_uiDraft->foliage=true;
        CHECK(plugin->apply_ui_draft());
        plugin->discard_ui_preview();
        plugin->update_zone_profile(0);
        CHECK(plugin->m_currentZoneId==103);
        verify(true,true);
        // UI edits are drafts: no runtime/INI change until Apply.
        plugin->m_uiDraft=plugin->current_settings();
        CHECK(!plugin->draft_pending());
        const float savedRange=plugin->m_propRange;
        plugin->m_uiDraft->range=3.37f;
        CHECK(plugin->draft_pending() && plugin->m_propRange==savedRange);
        CHECK(plugin->read_profile_float("zone.103","object_range",0)==savedRange);
        plugin->m_uiDraft->range=savedRange;
        CHECK(!plugin->draft_pending());
        plugin->m_uiDraft->range=3.37f;
        CHECK(plugin->apply_ui_draft());
        CHECK(!plugin->draft_pending() && plugin->m_propRange==3.37f);
        CHECK(plugin->read_profile_float("zone.103","object_range",0)==3.37f);
        // Interface preference survives reload without applying pending graphics.
        plugin->m_uiDraft->range=3.5f;
        CHECK(plugin->set_technical_descriptions(true));
        CHECK(plugin->read_profile_float("zone.103","object_range",0)==3.37f);
        CHECK(plugin->m_propRange==3.37f && plugin->draft_pending());
        plugin->m_technicalDescriptions=false;
        plugin->load_config();
        CHECK(plugin->m_technicalDescriptions && plugin->draft_pending());
        CHECK(plugin->set_technical_descriptions(false));
        plugin->m_technicalDescriptions=true;
        plugin->load_config();
        CHECK(!plugin->m_technicalDescriptions);
        // Immediate preview changes runtime without saving the profile.
        plugin->m_uiDraft=plugin->current_settings();
        plugin->m_uiDraft->range=3.9f;
        plugin->m_mipStartupPending=false;
        CHECK(plugin->preview_ui_draft());
        CHECK(!plugin->m_mipStartupPending && plugin->m_effectsEnabled);
        CHECK(plugin->m_propRange==3.9f && plugin->draft_pending());
        CHECK(plugin->read_profile_float("zone.103","object_range",0)==3.37f);
        plugin->discard_ui_preview();
        CHECK(plugin->m_propRange==3.37f && !plugin->m_uiDraft);
        CHECK(!plugin->m_mipStartupPending && plugin->m_effectsEnabled);
        plugin->m_uiDraft=plugin->current_settings();
        plugin->m_uiDraft->ground=!plugin->m_uiDraft->ground;
        CHECK(plugin->preview_ui_draft() && plugin->m_mipStartupPending);
        plugin->m_mipStartupPending=false;
        plugin->discard_ui_preview();
        CHECK(plugin->m_mipStartupPending);
        plugin->m_uiDraft=plugin->current_settings();
        // Failed persistence must leave Apply enabled, even after runtime changed.
        plugin->m_uiDraft->range=3.5f;
        strcpy_s(plugin->m_configPath,"Z:\\missing-vanaview-test\\settings.ini");
        CHECK(!plugin->apply_ui_draft() && plugin->draft_pending());
        strcpy_s(plugin->m_configPath,path);
        CHECK(plugin->apply_ui_draft() && !plugin->draft_pending());
        plugin->m_uiDraft->range=4.0f;
        CHECK(plugin->preview_ui_draft());
        plugin->update_zone_profile(102);
        CHECK(!plugin->m_uiDraft && plugin->m_propRange==2.0f);
        CHECK(plugin->read_profile_float("zone.103","object_range",0)==3.5f);
        plugin->m_uiDraft=plugin->current_settings();
        plugin->m_uiDraft->range=4.0f;
        CHECK(plugin->preview_ui_draft());
        plugin->m_windowOpen=true;
        command("/vv"); // Closing restores the saved settings.
        CHECK(!plugin->m_uiDraft && plugin->m_propRange==2.0f);
        CHECK(WritePrivateProfileStringA("terrain_groups_excluded","999","1",path));
        plugin->m_uiDraft=plugin->default_graphics_settings(plugin->m_terrainGroupZoneExcluded);
        CHECK(plugin->apply_ui_draft());
        CHECK(plugin->read_profile_float("props","range",0)==kDefaultPropRange);
        CHECK(plugin->read_profile_float("zone.103","object_range",0)==3.5f);
        CHECK(plugin->read_profile_float("terrain_groups_excluded","999",0)==1);
        CHECK(!plugin->m_technicalDescriptions);
        CHECK(plugin->stage_factory_defaults() && plugin->draft_pending());
        plugin->discard_ui_preview();
        CHECK(plugin->profile_section_exists("zone.103"));
        CHECK(plugin->profile_section_exists("terrain_groups_excluded"));
        CHECK(plugin->stage_factory_defaults() && plugin->apply_ui_draft());
        CHECK(!plugin->profile_section_exists("zone.103"));
        CHECK(!plugin->profile_section_exists("zone.102"));
        CHECK(!plugin->profile_section_exists("terrain_groups_excluded"));
        plugin->load_config();
        CHECK(plugin->m_technicalDescriptions && plugin->m_useZoneProfiles);
        CHECK(plugin->m_propRange==2);
        CHECK(plugin->stage_factory_defaults() && plugin->draft_pending());
        plugin->discard_ui_preview();
        plugin->m_terrainRangePatch.patched=false;
        plugin->restore_default_runtime();
        plugin->process_mip_command();
        verify(true,true);
        CHECK(plugin->m_useZoneProfiles && plugin->m_terrainGroupsEnabled);
        plugin->m_fillList.patched=false;
    }
};

// Execute the same capped-path instruction replacement with synthetic placement data.
__declspec(naked) static void cap_return() { __asm ret }
__declspec(naked) static float call_cap(const void* renderer, const void* placement, int flagged) {
    __asm {
        push esi
        push ebp
        mov esi, [esp+12]
        mov ebp, [esp+16]
        cmp dword ptr [esp+20], 0
        call vanaview_placement_cap
        pop ebp
        pop esi
        ret
    }
}
static void check_placement_cap() {
    static unsigned char renderer[0x39430]{}, placement[0xd8]{};
    const float scale = 1.5625f, authored = 1600.0f;
    std::memcpy(renderer+0x39428, &scale, 4);
    std::memcpy(placement+0xd0, &authored, 4);
    g_placementCapReturn = reinterpret_cast<uintptr_t>(&cap_return);
    for (unsigned zone : {123u,124u}) for (int active : {0,1})
        for (int flagged : {0,1}) for (float world : {900.0f,10000.0f}) {
            std::memcpy(renderer+0x3c, &zone, 4);
            std::memcpy(renderer+0x39424, &world, 4);
            FogDistanceScale::placementEnabled = active;
            CHECK(call_cap(renderer, placement, flagged) ==
                ((active && flagged) ? scale*authored : world));
        }
    FogDistanceScale::placementEnabled = 0;
}

// Run the native list-end replacement with the same x86 stack/register layout.
static uintptr_t testChunks;
static unsigned fillVisits;
static void __fastcall test_fill_visit(void* world, void*, int slot, uintptr_t node, int pass) {
    ++fillVisits;
    CHECK(reinterpret_cast<uintptr_t>(world)==terrainfill::renderer && slot==7 && node==123 && pass==9);
    CHECK(!terrainfill::admit(testChunks)); // already on the native list
    CHECK(terrainfill::admit(testChunks+terrainfill::stride));
    CHECK(!terrainfill::admit(testChunks+terrainfill::stride)); // same child in a second leaf
    CHECK(terrainfill::admit(testChunks+2*terrainfill::stride) == terrainfill::includeSmallScenery); // small prop
}
using terrainfill::after_list;
__declspec(naked) static void invoke_fill_end(uintptr_t world, uintptr_t tree, uintptr_t list) {
    __asm {
        push ebp
        push edi
        push ebx
        sub esp, 24h
        mov ebp, [esp+34h]
        mov eax, [esp+38h]
        mov [esp+18h], eax
        mov eax, [esp+3ch]
        mov [esp+20h], eax
        mov dword ptr [esp+1ch], 7
        mov edi, 9
        xor ebx, ebx
        jmp after_list
    }
}
__declspec(naked) static void test_fill_exit() {
    __asm {
        add esp, 24h
        pop ebx
        pop edi
        pop ebp
        ret
    }
}
static void check_fill() {
    static unsigned char world[0x39450]{}, root[0x80]{}, chunks[3*terrainfill::stride]{};
    testChunks = reinterpret_cast<uintptr_t>(chunks);
    auto address = reinterpret_cast<uintptr_t>(world);
    uintptr_t list[]{1,testChunks};
    *reinterpret_cast<uintptr_t*>(world+0x88)=testChunks;
    *reinterpret_cast<unsigned*>(world+0x84)=3;
    *reinterpret_cast<unsigned*>(world+0x3c)=102;
    *reinterpret_cast<uintptr_t*>(world+0x98)=reinterpret_cast<uintptr_t>(root);
    *reinterpret_cast<uintptr_t*>(root+0x68)=123;
    for (unsigned i=0;i<3;++i) {
        auto chunk = chunks+i*terrainfill::stride;
        *reinterpret_cast<uintptr_t*>(chunk+0x18)=1;
        *reinterpret_cast<float*>(chunk+0xf4)=i==2 ? 2.f : 50.f;
    }
    terrainfill::visit=reinterpret_cast<uintptr_t>(&test_fill_visit);
    terrainfill::listEnd=reinterpret_cast<uintptr_t>(&test_fill_exit);
    g_terrainGroupPolicy=0x10066;
    invoke_fill_end(address,address+0x98,reinterpret_cast<uintptr_t>(list));
    CHECK(fillVisits==1 && terrainfill::claimed[1] && !terrainfill::claimed[2] && !terrainfill::renderer);
    list[1]=testChunks+1;
    invoke_fill_end(address,address+0x98,reinterpret_cast<uintptr_t>(list));
    g_terrainGroupPolicy=0;
    list[1]=testChunks;
    invoke_fill_end(address,address+0x98,reinterpret_cast<uintptr_t>(list));
    g_terrainGroupPolicy = 0x10000 | 123;
    invoke_fill_end(address,address+0x98,reinterpret_cast<uintptr_t>(list)); // changing zones
    CHECK(fillVisits==1);
    *reinterpret_cast<unsigned*>(world+0x3c)=123;
    invoke_fill_end(address,address+0x98,0); // no native list
    CHECK(fillVisits==1);
    invoke_fill_end(address,address+0x98,reinterpret_cast<uintptr_t>(list));
    CHECK(fillVisits==2 && terrainfill::claimed[1] && !terrainfill::claimed[2]);
    g_terrainGroupPolicy=123; // excluded zone
    invoke_fill_end(address,address+0x98,reinterpret_cast<uintptr_t>(list));
    CHECK(fillVisits==2);
    g_terrainGroupPolicy=0x10000 | 123;
    terrainfill::includeSmallScenery=true;
    invoke_fill_end(address,address+0x98,reinterpret_cast<uintptr_t>(list));
    CHECK(terrainfill::claimed[1] && terrainfill::claimed[2]);
    terrainfill::includeSmallScenery=false;
    invoke_fill_end(address,address+0x98,reinterpret_cast<uintptr_t>(list));
    CHECK(terrainfill::claimed[1] && !terrainfill::claimed[2]);
    // One valid, unclaimed flag-2 placement, with a valid camera and bounds.
    terrainfill::renderer=address;
    auto candidate=testChunks+terrainfill::stride;
    chunks[terrainfill::stride+0x0a]=2;
    terrainfill::claimed[1]=0;
    CHECK(!terrainfill::admit(candidate));
    terrainfill::includeFarCopies=true;
    CHECK(terrainfill::admit(candidate));
    CHECK(!terrainfill::admit(candidate));
    terrainfill::includeFarCopies=false;
    terrainfill::claimed[1]=0;
    CHECK(!terrainfill::admit(candidate));
    // Only the exact Baileys panel defers to native visibility.
    chunks[terrainfill::stride+0x0a]=0;
    char mesh[25]{};
    std::memcpy(mesh+8, "b_00            ", 16);
    *reinterpret_cast<uintptr_t*>(candidate+0x18)=reinterpret_cast<uintptr_t>(mesh);
    g_terrainGroupPolicy=0x10000 | 161;
    CHECK(!terrainfill::admit(candidate) && !terrainfill::claimed[1]);
    g_terrainGroupPolicy=0x10000 | 138; // Castle Zvahl Baileys [S]
    CHECK(terrainfill::admit(candidate));
    terrainfill::claimed[1]=0;
    g_terrainGroupPolicy=0x10000 | 161;
    mesh[12]='a';
    CHECK(terrainfill::admit(candidate));
    terrainfill::renderer=0;
    g_terrainGroupPolicy=0;
}
int main(int argc,char** argv) {
    if (argc==3 && !std::strcmp(argv[1],"--horizon-profile")) { MipCommandTest::horizon_profile(argv[2]); return 0; }
    check_fill();
    CHECK(std::lround(draw_distance_to_slider(slider_to_draw_distance(150)))==40);
    check_placement_cap();
    char dir[MAX_PATH]{}, file[MAX_PATH]{};
    CHECK(GetTempPathA(MAX_PATH,dir) && GetTempFileNameA(dir,"vvm",0,file));
    if (argc==2) {
        CHECK(CopyFileA(argv[1],file,FALSE));
        MipCommandTest::verify_legacy_copy(file);
        CHECK(DeleteFileA(file));
    }
    MipCommandTest::presets(file);
    CHECK(WritePrivateProfileStringA("general","version","3",file));
    MipCommandTest::run(file);
    CHECK(DeleteFileA(file));
    std::puts("PASS: manual commands, preview isolation, profile capabilities, defaults and INI reload.");
}
