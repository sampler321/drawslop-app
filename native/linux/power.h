// Whether there is power to spare, for work that only helps later: see android/sharp_page.h. As /sys tells it: a laptop that is nearly empty and not plugged in, or one that was told to save power.
#pragma once
#include <dirent.h>
static bool powerShort(const std::string& sys = "/sys") {
 auto says = [](const std::string& p) { char b[64] = ""; if (FILE* f = fopen(p.c_str(), "r")) { if (!fgets(b, sizeof b, f)) b[0] = 0; fclose(f); } std::string s(b); while (!s.empty() && (unsigned char)s.back() <= 32) s.pop_back(); return s; };
 if (says(sys + "/firmware/acpi/platform_profile") == "low-power") return true;
 bool low = false;
 const std::string d = sys + "/class/power_supply";
 if (DIR* o = opendir(d.c_str())) {
  while (const dirent* e = readdir(o)) {
   const std::string p = d + "/" + e->d_name;
   if (e->d_name[0] == '.' || says(p + "/type") != "Battery" || says(p + "/scope") == "Device") continue; // the last: of a mouse or a pen
   const std::string left = says(p + "/capacity");
   if (!left.empty() && atoi(left.c_str()) < 20 && says(p + "/status") == "Discharging") low = true;
  }
  closedir(o);
 }
 return low;
}
