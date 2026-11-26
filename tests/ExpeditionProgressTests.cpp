#include "ExpeditionProgress.h"
#include <iostream>
#include <stdexcept>

void Require(bool condition, const char* message)
{
    if (!condition)
    {
        throw std::runtime_error(message);
    }
}

int main()
{
    ExpeditionProgress progress;
    Require(!progress.Accept(0), "Must discover the village first");
    Require(progress.Discover(0) && !progress.Discover(0), "Discovery is awarded once");
    Require(!progress.Discover(-1) && !progress.Discover(5), "Invalid village rejected");
    progress.RecordKill({0, 0});
    Require(progress.Accept(0) && !progress.Accept(0), "Accept once");
    Require(progress.Quest(0).kills == 0, "Earlier kills do not complete a new contract");
    progress.RecordKill({55, 0});
    Require(progress.Quest(0).kills == 0, "Distant kills do not count");
    Require(progress.Report(0) == 0, "Unfinished hunt has no reward");
    for (int i = 0; i < 8; ++i)
    {
        progress.RecordKill({15, 0});
    }
    Require(progress.Quest(0).kills == 5 && progress.Report(0) == 60, "Hunt caps and rewards once");
    Require(progress.Report(0) == 0, "Supply stage requires inventory");
    for (int i = 0; i < 3; ++i)
    {
        Require(progress.Collect(false), "Collect supplies");
    }
    Require(progress.Report(0) == 60 && progress.Scrap() == 0, "Donation consumes supplies");
    Require(progress.Report(0) == 0, "Donation cannot be claimed twice");
    Require(progress.Deliver(0, 2) == 0, "Wrong recipient rejected");
    Require(progress.Deliver(0, 1) == 100 && progress.Deliver(0, 1) == 0, "Delivery rewarded once");
    Require(progress.CompletedCount() == 1 && progress.Reputation(0) == 30, "Reputation follows completed work");
    int beforePurchase = progress.Credits();
    Require(progress.MedicinePrice(0) == 6 && progress.MedicinePrice(2) == 8, "Reputation discount is local");
    Require(progress.BuyMedicine(0) && progress.Credits() == beforePurchase - 6, "Discounted purchase charged once");
    Require(!progress.BuyMedicine(-1), "Invalid shop rejected");
    progress.SetHome(4);
    Require(progress.Home() == 0, "Undiscovered home rejected");
    progress.Discover(4);
    progress.SetHome(4);
    Require(progress.Home() == 4, "Discovered home accepted");
    while (progress.Collect(false))
    {
    }
    int credits = progress.Credits();
    Require(!progress.BuyMedicine() && progress.Credits() == credits, "Full bag cannot spend money");
    Require(progress.CraftMedicine(), "Crafting frees space in full bag");
    Require(progress.Medicine() + progress.Scrap() == 28, "Crafting inventory accounting");
    while (progress.UseMedicine())
    {
    }
    Require(!progress.UseMedicine(), "Medicine never becomes negative");
    std::cout << "PASS: discovery, local contracts, single rewards, inventory, services, respawn home\n";
}
