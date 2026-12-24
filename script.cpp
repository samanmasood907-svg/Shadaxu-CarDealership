#include "natives.h"
#include "types.h"
#include "enums.h"
#include "main.h"
#include <windows.h>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cstdio>

const Vector3 DEALERSHIP_LOC = { -33.77f, -1102.02f, 26.42f }; // Blue: Car Shop
const Vector3 MARKET_LOC     = { -56.45f, -1096.80f, 26.42f }; // Yellow: Online Market
const Vector3 GARAGE_LOC     = { -28.10f, -1086.50f, 26.42f }; // Green: Parking Garage
const Vector3 PREVIEW_LOC    = { -47.50f, -1097.50f, 26.42f }; // 3D Preview Spot
const Vector3 SPAWN_OUT_LOC  = { -18.50f, -1079.20f, 26.67f }; // Vehicle Spawn Spot

struct VehicleData { std::string cat, name, model; int price; };
struct OwnedCar    { std::string id, name, model; int price; bool listed; };
struct MarketItem  { std::string id, seller, name, model; int price; };

std::vector<VehicleData> shopCars = {
    { "Super", "Pegassi Ignus", "ignus", 3500000 },
    { "Super", "Benefactor Krieger", "krieger", 3300000 },
    { "Super", "Truffade Thrax", "thrax", 3100000 },
    { "Super", "Pegassi Tezeract", "tezeract", 2800000 },
    { "Super", "Grotti Furia", "furia", 2750000 },
    { "Super", "Progen T20", "t20", 2200000 },
    { "Super", "Truffade Adder", "adder", 1500000 },
    { "Super", "Pegassi Zentorno", "zentorno", 1350000 },
    { "Sports", "Karin Calico GTF", "calico", 1250000 },
    { "Sports", "Ubermacht Cypher", "cypher", 1150000 },
    { "Sports", "Karin Sultan RS", "sultanrs", 650000 },
    { "Sports", "Annis Elegy RH8", "elegy2", 450000 },
    { "SUV", "Pegassi Toros", "toros", 1450000 },
    { "SUV", "Dubsta 6x6", "dubsta3", 1400000 },
    { "SUV", "Mercedes G-Class", "dubsta2", 750000 },
    { "Muscle", "Buffalo STX", "buffalo4", 1350000 },
    { "Muscle", "Gauntlet Hellfire", "gauntlet4", 890000 },
    { "Bike", "Pegassi Oppressor", "oppressor", 3500000 },
    { "Bike", "Nagasaki Shotaro", "shotaro", 2100000 },
    { "Bike", "Pegassi Bati 801", "bati", 250000 }
};

Vehicle activeVeh = 0, previewVeh = 0;
Cam previewCam = 0;
std::string activeCarId = "";
int menuType = 0, menuIndex = 0, sellPrice = 250000;
int GetCash() {
    int cash = 0;
    if (NETWORK::NETWORK_IS_SESSION_STARTED()) {
        int c = 0; STATS::STAT_GET_INT(GAMEPLAY::GET_HASH_KEY("MPPLY_LAST_MP_CHAR"), &c, -1);
        char s[64]; sprintf_s(s, "MP%d_WALLET_BALANCE", c);
        STATS::STAT_GET_INT(GAMEPLAY::GET_HASH_KEY(s), &cash, -1);
    } else {
        STATS::STAT_GET_INT(GAMEPLAY::GET_HASH_KEY("SP0_TOTAL_CASH"), &cash, -1);
    }
    return cash;
}

void AddCash(int amount) {
    int next = std::max(0, GetCash() + amount);
    if (NETWORK::NETWORK_IS_SESSION_STARTED()) {
        int c = 0; STATS::STAT_GET_INT(GAMEPLAY::GET_HASH_KEY("MPPLY_LAST_MP_CHAR"), &c, -1);
        char s[64]; sprintf_s(s, "MP%d_WALLET_BALANCE", c);
        STATS::STAT_SET_INT(GAMEPLAY::GET_HASH_KEY(s), next, true);
    } else {
        STATS::STAT_SET_INT(GAMEPLAY::GET_HASH_KEY("SP0_TOTAL_CASH"), next, true);
    }
}

std::string MyName() {
    const char* n = PLAYER::GET_PLAYER_NAME(PLAYER::PLAYER_ID());
    return (n && n[0]) ? std::string(n) : "SHADAXU_Player";
}

std::vector<OwnedCar> LoadOwned() {
    std::vector<OwnedCar> v; std::ifstream f("shadaxu_owned.txt"); std::string l;
    while (std::getline(f, l)) {
        std::stringstream ss(l); OwnedCar c; std::string p, lst;
        if (std::getline(ss, c.id, '|') && std::getline(ss, c.name, '|') && std::getline(ss, c.model, '|') && std::getline(ss, p, '|') && std::getline(ss, lst, '|')) {
            c.price = std::stoi(p); c.listed = (lst == "1"); v.push_back(c);
        }
    }
    return v;
}

void SaveOwned(const std::vector<OwnedCar>& v) {
    std::ofstream f("shadaxu_owned.txt", std::ios::trunc);
    for (auto& c : v) f << c.id << "|" << c.name << "|" << c.model << "|" << c.price << "|" << (c.listed ? "1" : "0") << "\n";
}

std::vector<MarketItem> LoadMarket() {
    std::vector<MarketItem> v; std::ifstream f("shadaxu_market.txt"); std::string l;
    while (std::getline(f, l)) {
        std::stringstream ss(l); MarketItem m; std::string p;
        if (std::getline(ss, m.id, '|') && std::getline(ss, m.seller, '|') && std::getline(ss, m.name, '|') && std::getline(ss, m.model, '|') && std::getline(ss, p, '|')) {
            m.price = std::stoi(p); v.push_back(m);
        }
    }
    return v;
}

void SaveMarket(const std::vector<MarketItem>& v) {
    std::ofstream f("shadaxu_market.txt", std::ios::trunc);
    for (auto& m : v) f << m.id << "|" << m.seller << "|" << m.name << "|" << m.model << "|" << m.price << "\n";
}

void CheckSales() {
    std::ifstream in("shadaxu_pay.txt"); if (!in.good()) return;
    std::vector<std::string> keep; std::string l; bool paid = false;
    while (std::getline(in, l)) {
        std::stringstream ss(l); std::string s, id, amt;
        if (std::getline(ss, s, '|') && std::getline(ss, id, '|') && std::getline(ss, amt, '|')) {
            if (s == MyName()) {
                AddCash(std::stoi(amt));
                auto own = LoadOwned();
                own.erase(std::remove_if(own.begin(), own.end(), [&](OwnedCar& c){ return c.id == id; }), own.end());
                SaveOwned(own); paid = true;
            } else keep.push_back(l);
        }
    }
    in.close();
    if (paid) { std::ofstream out("shadaxu_pay.txt", std::ios::trunc); for (auto& r : keep) out << r << "\n"; }
}
void Notify(const std::string& msg) {
    UI::_SET_NOTIFICATION_TEXT_ENTRY("STRING");
    UI::_ADD_TEXT_COMPONENT_STRING((char*)msg.c_str());
    UI::_DRAW_NOTIFICATION(false, false);
}

void ClearPreview() {
    if (ENTITY::DOES_ENTITY_EXIST(previewVeh)) { VEHICLE::DELETE_VEHICLE(&previewVeh); previewVeh = 0; }
    if (CAM::DOES_CAM_EXIST(previewCam)) { CAM::RENDER_SCRIPT_CAMS(false, false, 0, true, false); CAM::DESTROY_CAM(previewCam, false); previewCam = 0; }
}

void ShowPreview(const std::string& modelName) {
    static std::string last = "";
    if (last == modelName && ENTITY::DOES_ENTITY_EXIST(previewVeh)) {
        ENTITY::SET_ENTITY_HEADING(previewVeh, ENTITY::GET_ENTITY_HEADING(previewVeh) + 0.6f);
        return;
    }
    if (ENTITY::DOES_ENTITY_EXIST(previewVeh)) { VEHICLE::DELETE_VEHICLE(&previewVeh); previewVeh = 0; }
    Hash m = GAMEPLAY::GET_HASH_KEY((char*)modelName.c_str());
    if (STREAMING::IS_MODEL_VALID(m)) {
        STREAMING::REQUEST_MODEL(m);
        for (int i = 0; !STREAMING::HAS_MODEL_LOADED(m) && i < 80; i++) WAIT(0);
        if (STREAMING::HAS_MODEL_LOADED(m)) {
            previewVeh = VEHICLE::CREATE_VEHICLE(m, PREVIEW_LOC.x, PREVIEW_LOC.y, PREVIEW_LOC.z, 120.0f, false, false);
            ENTITY::FREEZE_ENTITY_POSITION(previewVeh, true);
            ENTITY::SET_ENTITY_COLLISION(previewVeh, false, false);
            last = modelName;
            if (!CAM::DOES_CAM_EXIST(previewCam)) {
                previewCam = CAM::CREATE_CAM("DEFAULT_SCRIPTED_CAMERA", true);
                CAM::SET_CAM_COORD(previewCam, PREVIEW_LOC.x + 4.8f, PREVIEW_LOC.y - 4.8f, PREVIEW_LOC.z + 1.8f);
                CAM::POINT_CAM_AT_COORD(previewCam, PREVIEW_LOC.x, PREVIEW_LOC.y, PREVIEW_LOC.z + 0.5f);
                CAM::RENDER_SCRIPT_CAMS(true, false, 0, true, false);
            }
        }
    }
}

void DrawText2D(const std::string& t, float x, float y, float sc, int r, int g, int b, bool center) {
    UI::SET_TEXT_FONT(4); UI::SET_TEXT_SCALE(sc, sc); UI::SET_TEXT_COLOUR(r, g, b, 255);
    UI::SET_TEXT_CENTRE(center); UI::SET_TEXT_OUTLINE();
    UI::_SET_TEXT_ENTRY("STRING"); UI::_ADD_TEXT_COMPONENT_STRING((char*)t.c_str()); UI::_DRAW_TEXT(x, y);
}

void DrawUI(const std::string& title, const std::vector<std::pair<std::string, std::string>>& rows) {
    GRAPHICS::DRAW_RECT(0.17f, 0.12f, 0.28f, 0.065f, 10, 18, 35, 245);
    DrawText2D("SHADAXU", 0.17f, 0.095f, 0.78f, 0, 200, 255, true);
    GRAPHICS::DRAW_RECT(0.17f, 0.168f, 0.28f, 0.032f, 0, 0, 0, 225);
    DrawText2D(title, 0.038f, 0.155f, 0.36f, 255, 255, 255, false);
    DrawText2D("$" + std::to_string(GetCash()), 0.235f, 0.155f, 0.38f, 80, 255, 120, false);

    int start = (menuIndex / 10) * 10, end = std::min(start + 10, (int)rows.size());
    for (int i = start; i < end; i++) {
        float y = 0.202f + ((i - start) * 0.036f);
        bool sel = (i == menuIndex);
        GRAPHICS::DRAW_RECT(0.17f, y, 0.28f, 0.034f, sel ? 0 : 18, sel ? 150 : 18, sel ? 255 : 22, 225);
        DrawText2D(rows[i].first, 0.038f, y - 0.013f, 0.36f, 255, 255, 255, false);
        DrawText2D(rows[i].second, 0.235f, y - 0.013f, 0.36f, sel ? 255 : 110, 240, sel ? 0 : 120, false);
    }
}

void SpawnCar(const OwnedCar& car) {
    if (activeVeh != 0 && ENTITY::DOES_ENTITY_EXIST(activeVeh)) {
        Vector3 p = ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), true);
        Vector3 v = ENTITY::GET_ENTITY_COORDS(activeVeh, true);
        if (!ENTITY::IS_ENTITY_DEAD(activeVeh) && VEHICLE::GET_VEHICLE_ENGINE_HEALTH(activeVeh) > 0 && SYSTEM::VDIST(p.x, p.y, p.z, v.x, v.y, v.z) < 180.0f) {
            Notify("~r~[SHADAXU]~w~ Car already active! Destroy it or move far away.");
            return;
        }
        VEHICLE::DELETE_VEHICLE(&activeVeh);
    }
    Hash m = GAMEPLAY::GET_HASH_KEY((char*)car.model.c_str());
    STREAMING::REQUEST_MODEL(m);
    while (!STREAMING::HAS_MODEL_LOADED(m)) WAIT(0);
    activeVeh = VEHICLE::CREATE_VEHICLE(m, SPAWN_OUT_LOC.x, SPAWN_OUT_LOC.y, SPAWN_OUT_LOC.z, 160.0f, true, false);
    activeCarId = car.id;
    PED::SET_PED_INTO_VEHICLE(PLAYER::PLAYER_PED_ID(), activeVeh, -1);
    ClearPreview(); menuType = 0;
    Notify("~g~[SHADAXU]~w~ Spawned: " + car.name);
}
void AddMapBlip(Vector3 pos, int sprite, int color, const char* name) {
    Blip b = UI::ADD_BLIP_FOR_COORD(pos.x, pos.y, pos.z);
    UI::SET_BLIP_SPRITE(b, sprite); UI::SET_BLIP_COLOUR(b, color); UI::SET_BLIP_AS_SHORT_RANGE(b, true);
    UI::BEGIN_TEXT_COMMAND_SET_BLIP_NAME("STRING"); UI::_ADD_TEXT_COMPONENT_STRING((char*)name); UI::END_TEXT_COMMAND_SET_BLIP_NAME(b);
}

void ScriptMain() {
    AddMapBlip(DEALERSHIP_LOC, 225, 3, "SHADAXU Car Dealership");
    AddMapBlip(MARKET_LOC, 500, 5, "SHADAXU Online Market");
    AddMapBlip(GARAGE_LOC, 357, 2, "SHADAXU Parking Garage");
    int timer = 0;

    while (true) {
        if (++timer > 120) { CheckSales(); timer = 0; }
        Vector3 p = ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), true);

        GRAPHICS::DRAW_MARKER(1, DEALERSHIP_LOC.x, DEALERSHIP_LOC.y, DEALERSHIP_LOC.z - 1.0f, 0,0,0,0,0,0, 1.8f,1.8f,1.0f, 0,120,255,185, false,true,2,false,0,0,false);
        GRAPHICS::DRAW_MARKER(1, MARKET_LOC.x, MARKET_LOC.y, MARKET_LOC.z - 1.0f, 0,0,0,0,0,0, 1.8f,1.8f,1.0f, 255,215,0,185, false,true,2,false,0,0,false);
        GRAPHICS::DRAW_MARKER(1, GARAGE_LOC.x, GARAGE_LOC.y, GARAGE_LOC.z - 1.0f, 0,0,0,0,0,0, 1.8f,1.8f,1.0f, 0,230,90,185, false,true,2,false,0,0,false);

        if (menuType == 0) {
            if (SYSTEM::VDIST(p.x, p.y, p.z, DEALERSHIP_LOC.x, DEALERSHIP_LOC.y, DEALERSHIP_LOC.z) < 2.2f && CONTROLS::IS_CONTROL_JUST_PRESSED(0, 51)) { menuType = 1; menuIndex = 0; }
            if (SYSTEM::VDIST(p.x, p.y, p.z, MARKET_LOC.x, MARKET_LOC.y, MARKET_LOC.z) < 2.2f && CONTROLS::IS_CONTROL_JUST_PRESSED(0, 51)) { menuType = 2; menuIndex = 0; }
            if (SYSTEM::VDIST(p.x, p.y, p.z, GARAGE_LOC.x, GARAGE_LOC.y, GARAGE_LOC.z) < 2.2f && CONTROLS::IS_CONTROL_JUST_PRESSED(0, 51)) { menuType = 5; menuIndex = 0; }
        } else {
            bool up = CONTROLS::IS_CONTROL_JUST_PRESSED(0, 172), dn = CONTROLS::IS_CONTROL_JUST_PRESSED(0, 173);
            bool lt = CONTROLS::IS_CONTROL_JUST_PRESSED(0, 174), rt = CONTROLS::IS_CONTROL_JUST_PRESSED(0, 175);
            bool ok = CONTROLS::IS_CONTROL_JUST_PRESSED(0, 201) || CONTROLS::IS_CONTROL_JUST_PRESSED(0, 51);
            bool bk = CONTROLS::IS_CONTROL_JUST_PRESSED(0, 202);

            if (menuType == 1) { // Dealership
                int n = (int)shopCars.size(); if (up) menuIndex = (menuIndex - 1 + n) % n; if (dn) menuIndex = (menuIndex + 1) % n;
                ShowPreview(shopCars[menuIndex].model);
                std::vector<std::pair<std::string, std::string>> rows;
                for (auto& c : shopCars) rows.push_back({ c.name, "$" + std::to_string(c.price) });
                DrawUI("CAR DEALERSHIP", rows);
                if (ok && GetCash() >= shopCars[menuIndex].price) {
                    AddCash(-shopCars[menuIndex].price);
                    auto own = LoadOwned();
                    own.push_back({ MyName() + "_" + std::to_string(GAMEPLAY::GET_GAME_TIMER()), shopCars[menuIndex].name, shopCars[menuIndex].model, shopCars[menuIndex].price, false });
                    SaveOwned(own); Notify("~g~[SHADAXU]~w~ Purchased! Check Parking Garage.");
                }
                if (bk) { ClearPreview(); menuType = 0; }
            }
            else if (menuType == 2) { // Online Market 2 Lists
                ClearPreview(); if (up || dn) menuIndex = 1 - menuIndex;
                DrawUI("ONLINE CAR MARKET", { {"1. Buy Online Cars", "Open"}, {"2. Sell / Manage My Cars", "Open"} });
                if (ok) { menuType = (menuIndex == 0) ? 3 : 4; menuIndex = 0; }
                if (bk) menuType = 0;
            }
            else if (menuType == 3) { // Buy Online
                auto mkt = LoadMarket();
                std::vector<std::pair<std::string, std::string>> rows;
                for (auto& m : mkt) rows.push_back({ m.name + " [" + m.seller + "]", "$" + std::to_string(m.price) });
                if (rows.empty()) { ClearPreview(); rows.push_back({"No cars online", ""}); }
                else {
                    int n = (int)mkt.size(); if (menuIndex >= n) menuIndex = 0;
                    if (up) menuIndex = (menuIndex - 1 + n) % n; if (dn) menuIndex = (menuIndex + 1) % n;
                    ShowPreview(mkt[menuIndex].model);
                    if (ok && mkt[menuIndex].seller != MyName() && GetCash() >= mkt[menuIndex].price) {
                        AddCash(-mkt[menuIndex].price);
                        auto own = LoadOwned(); own.push_back({ mkt[menuIndex].id, mkt[menuIndex].name, mkt[menuIndex].model, mkt[menuIndex].price, false }); SaveOwned(own);
                        std::ofstream pay("shadaxu_pay.txt", std::ios::app); pay << mkt[menuIndex].seller << "|" << mkt[menuIndex].id << "|" << mkt[menuIndex].price << "\n";
                        mkt.erase(mkt.begin() + menuIndex); SaveMarket(mkt); Notify("~g~[SHADAXU]~w~ Bought from player!");
                    }
                }
                DrawUI("BUY ONLINE CARS", rows);
                if (bk) { ClearPreview(); menuType = 2; menuIndex = 0; }
            }
            else if (menuType == 4) { // Sell / Cancel Online
                auto own = LoadOwned();
                if (lt && sellPrice > 50000) sellPrice -= 50000; if (rt) sellPrice += 50000;
                std::vector<std::pair<std::string, std::string>> rows;
                for (auto& c : own) rows.push_back({ c.name, c.listed ? "[CANCEL SALE]" : ("$" + std::to_string(sellPrice)) });
                if (rows.empty()) { ClearPreview(); rows.push_back({"No cars owned", ""}); }
                else {
                    int n = (int)own.size(); if (menuIndex >= n) menuIndex = 0;
                    if (up) menuIndex = (menuIndex - 1 + n) % n; if (dn) menuIndex = (menuIndex + 1) % n;
                    ShowPreview(own[menuIndex].model);
                    if (ok) {
                        auto mkt = LoadMarket();
                        if (!own[menuIndex].listed) {
                            own[menuIndex].listed = true;
                            mkt.push_back({ own[menuIndex].id, MyName(), own[menuIndex].name, own[menuIndex].model, sellPrice });
                            Notify("~g~[SHADAXU]~w~ Listed on Online Market!");
                        } else {
                            own[menuIndex].listed = false; std::string id = own[menuIndex].id;
                            mkt.erase(std::remove_if(mkt.begin(), mkt.end(), [&](MarketItem& m){ return m.id == id; }), mkt.end());
                            Notify("~y~[SHADAXU]~w~ Cancelled sale!");
                        }
                        SaveMarket(mkt); SaveOwned(own);
                    }
                }
                DrawUI("SELL CARS (L/R: Price)", rows);
                if (bk) { ClearPreview(); menuType = 2; menuIndex = 0; }
            }
            else if (menuType == 5) { // Parking Garage
                auto own = LoadOwned();
                std::vector<std::pair<std::string, std::string>> rows;
                for (auto& c : own) rows.push_back({ c.name, c.listed ? "[ON MARKET]" : (activeCarId == c.id ? "[ACTIVE]" : "[SPAWN]") });
                if (rows.empty()) { ClearPreview(); rows.push_back({"Garage is empty", ""}); }
                else {
                    int n = (int)own.size(); if (menuIndex >= n) menuIndex = 0;
                    if (up) menuIndex = (menuIndex - 1 + n) % n; if (dn) menuIndex = (menuIndex + 1) % n;
                    ShowPreview(own[menuIndex].model);
                    if (ok && !own[menuIndex].listed) SpawnCar(own[menuIndex]);
                }
                DrawUI("PARKING GARAGE", rows);
                if (bk) { ClearPreview(); menuType = 0; }
            }
        }
        WAIT(0);
    }
}

BOOL APIENTRY DllMain(HMODULE h, DWORD r, LPVOID) {
    if (r == DLL_PROCESS_ATTACH) scriptRegister(h, ScriptMain);
    else if (r == DLL_PROCESS_DETACH) scriptUnregister(h);
    return TRUE;
}
