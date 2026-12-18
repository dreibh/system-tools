// ==========================================================================
//         ____            _                     _____           _
//        / ___| _   _ ___| |_ ___ _ __ ___     |_   _|__   ___ | |___
//        \___ \| | | / __| __/ _ \ '_ ` _ \ _____| |/ _ \ / _ \| / __|
//         ___) | |_| \__ \ ||  __/ | | | | |_____| | (_) | (_) | \__ \.
//        |____/ \__, |___/\__\___|_| |_| |_|     |_|\___/ \___/|_|___/
//               |___/
//                             --- System-Tools ---
//                  https://www.nntb.no/~dreibh/system-tools/
// ==========================================================================
//
// System-Info
// Copyright (C) 2013-2027 by Thomas Dreibholz
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <http://www.gnu.org/licenses/>.
//
// Contact: thomas.dreibholz@gmail.com

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <clocale>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <displaywidth.h>
#include <filesystem>
#include <format>
#include <fstream>
#include <getopt.h>
#include <iostream>
#include <libsysteminfo.h>
#include <locale>
#include <propertyformatter.h>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined(_WIN32)
#include <winsock2.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

#if defined(ENABLE_NLS)
#include <libintl.h>
#else
#define gettext(string)                          (string)
#define ngettext(singular, plural, count)        (((count) == 1) ? (singular) : (plural))
#define bindtextdomain(domain, directory)        (directory)
#define textdomain(domain)                       (domain)
#define bind_textdomain_codeset(domain, codeset) (codeset)
#endif

#include "package-version.h"


// ###### Helper to trim whitespace from strings ############################
static std::string trimString(std::string_view stringView)
{
   const auto firstNonSpace = stringView.find_first_not_of(" \t\r\n");
   if(firstNonSpace == std::string_view::npos) {
      return "";
   }
   const auto lastNonSpace = stringView.find_last_not_of(" \t\r\n");
   return std::string(stringView.substr(firstNonSpace, lastNonSpace - firstNonSpace + 1));
}


// ###### Helper to unescape ANSI escape sequence strings ###################
static std::string unescapeColorString(std::string_view input)
{
   std::string trimmed = trimString(input);
   if((trimmed.length() >= 2) &&
      (((trimmed.front() == '"') && (trimmed.back() == '"')) ||
       ((trimmed.front() == '\'') && (trimmed.back() == '\'')))) {
      trimmed = trimmed.substr(1, trimmed.length() - 2);
   }

   std::string result;
   for(size_t index = 0; index < trimmed.length(); ++index) {
      if((trimmed[index] == '\\') && (index + 1 < trimmed.length())) {
         // \e or \E
         if((trimmed[index + 1] == 'e') || (trimmed[index + 1] == 'E')) {
            result += '\x1b';
            ++index;
            continue;
         }
         // \033
         if((trimmed[index + 1] == '0') && (index + 3 < trimmed.length()) &&
            (trimmed[index + 2] == '3') && (trimmed[index + 3] == '3')) {
            result += '\x1b';
            index += 3;
            continue;
         }
         // \x1b, \X1b, \x1B, or \X1B
         if(((trimmed[index + 1] == 'x') || (trimmed[index + 1] == 'X')) &&
            (index + 3 < trimmed.length()) &&
            (trimmed[index + 2] == '1') &&
            ((trimmed[index + 3] == 'b') || (trimmed[index + 3] == 'B'))) {
            result += '\x1b';
            index += 3;
            continue;
         }
         // Escaped backslash
         if(trimmed[index + 1] == '\\') {
            result += '\\';
            ++index;
            continue;
         }
      }
      result += trimmed[index];
   }
   return result;
}


// ###### Struct for Color Settings #########################################
struct ColorSettings {
   std::string Basic               { unescapeColorString(R"(\e[33m)") };
   std::string Network             { unescapeColorString(R"(\e[34m)") };
   std::string Prefix              { unescapeColorString(R"(\e[36m)") };
   std::string Inactive            { unescapeColorString(R"(\e[37m)") };
   std::string None                { unescapeColorString(R"(\e[0m)") };

   std::string BatteryFull         { unescapeColorString(R"(\e[32m)") };
   std::string BatteryCharging     { unescapeColorString(R"(\e[33m)") };
   std::string BatteryNotCharging  { unescapeColorString(R"(\e[38m)") };
   std::string BatteryDischarging  { unescapeColorString(R"(\e[35m)") };

   std::string DiskNormal          { unescapeColorString(R"(\e[32m)") };
   std::string Disk80Percent       { unescapeColorString(R"(\e[33m)") };
   std::string Disk95Percent       { unescapeColorString(R"(\e[31m)") };
};

static ColorSettings colors;


// ###### Parse key-value pairs from configuration file #####################
static void parseConfigurationFile(const std::filesystem::path& configPath)
{
   std::ifstream configFileStream{ configPath };
   if(!configFileStream.is_open()) {
      return;
   }

   std::string line;
   while(std::getline(configFileStream, line)) {
      const auto commentPosition = line.find('#');
      if(commentPosition != std::string::npos) {
         line = line.substr(0, commentPosition);
      }

      const auto delimiterPosition = line.find('=');
      if(delimiterPosition == std::string::npos) {
         continue;
      }

      const std::string key   = trimString(line.substr(0, delimiterPosition));
      const std::string value = unescapeColorString(line.substr(delimiterPosition + 1));

      if(key == "color_basic") {
         colors.Basic = value;
      }
      else if(key == "color_network") {
         colors.Network = value;
      }
      else if(key == "color_prefix") {
         colors.Prefix = value;
      }
      else if(key == "color_inactive") {
         colors.Inactive = value;
      }
      else if(key == "color_none") {
         colors.None = value;
      }
      else if(key == "color_battery_full") {
         colors.BatteryFull = value;
      }
      else if(key == "color_battery_charging") {
         colors.BatteryCharging = value;
      }
      else if(key == "color_battery_not_charging") {
         colors.BatteryNotCharging = value;
      }
      else if(key == "color_battery_discharging") {
         colors.BatteryDischarging = value;
      }
      else if(key == "color_disk_normal") {
         colors.DiskNormal = value;
      }
      else if(key == "color_disk_80percent") {
         colors.Disk80Percent = value;
      }
      else if(key == "color_disk_95percent") {
         colors.Disk95Percent = value;
      }
   }
}


// ###### C++20 gettext runtime format helper ###############################
template<typename... Args>
static std::string formatText(std::string_view formatString,
                              const Args&...   arguments)
{
   try {
      return std::vformat(formatString, std::make_format_args(arguments...));
   }
   catch(const std::format_error&) {
      return std::string(formatString);
   }
}


// ###### Read configuration file with fallback locale discovery ############
static void readConfiguration(const std::string&              customConfigurationFile,
                              const std::vector<std::string>& scriptDirectories)
{
   std::error_code errorCode;

   if(!customConfigurationFile.empty()) {
      const std::filesystem::path customPath{ customConfigurationFile };
      if(!std::filesystem::is_regular_file(customPath, errorCode)) {
         // TRANSLATORS: Error message when configuration file specified via
         // -C|--config cannot be found:
         // {0} = file path
         std::cerr << formatText(gettext("ERROR: Unable to find configuration file {0}!"),
                                 customConfigurationFile) << '\n';
         std::exit(1);
      }
      parseConfigurationFile(customPath);
      return;
   }

   for(const auto& directory : scriptDirectories) {
      const std::filesystem::path scriptDirectoryPath{ directory };
      const std::filesystem::path configPath = scriptDirectoryPath.parent_path() / "system-info.conf";

      if(std::filesystem::is_regular_file(configPath, errorCode)) {
         parseConfigurationFile(configPath);
         break;
      }
   }
}


// ###### Isolate parenthesized spans in RTL text ###########################
static std::string isolateBidiParentheses(std::string_view sv,
                                          const bool       isRtl)
{
   if(!isRtl || sv.empty()) {
      return std::string(sv);
   }

   static constexpr std::string_view utf8Lrm = "\xe2\x80\x8e"; // U+200E
   static constexpr std::string_view utf8Rlm = "\xe2\x80\x8f"; // U+200F
   static constexpr std::string_view utf8Lri = "\xe2\x81\xa6"; // U+2066
   static constexpr std::string_view utf8Rli = "\xe2\x81\xa7"; // U+2067
   static constexpr std::string_view utf8Pdi = "\xe2\x81\xa9"; // U+2069

   std::string result;
   result.reserve(sv.size() + 32);

   size_t i = 0;
   while(i < sv.size()) {
      if(sv[i] == '(') {
         size_t      j          = i + 1;
         bool        validSpan  = true;
         bool        onlyAscii  = true;
         bool        hasContent = false;
         std::string asciiInner;

         while((j < sv.size()) && (sv[j] != ')')) {
            if((sv[j] == '(') || (sv[j] == '\x1b') || (sv[j] == '\n')) {
               validSpan = false;
               break;
            }
            const std::string_view rem = sv.substr(j);
            if(rem.starts_with(utf8Lrm) || rem.starts_with(utf8Rlm)) {
               j += utf8Lrm.size();
               continue;
            }
            const auto byte = static_cast<unsigned char>(sv[j]);
            if(byte >= 0x80) {
               onlyAscii  = false;
               hasContent = true;
            }
            else {
               if(std::isalnum(byte) != 0) {
                  hasContent = true;
               }
               if(onlyAscii) {
                  asciiInner += sv[j];
               }
            }
            j++;
         }

         if(validSpan && hasContent && (j < sv.size()) && (sv[j] == ')')) {
            if(onlyAscii) {
               result += utf8Lrm;
               result += '(';
               result += asciiInner;
               result += ')';
               result += utf8Lrm;
            }
            else {
               result += utf8Rlm;
               result += utf8Lri;
               result += '(';
               result += utf8Rli;
               result.append(sv.data() + i + 1, j - (i + 1));
               result += utf8Pdi;
               result += ')';
               result += utf8Pdi;
               result += utf8Rlm;
            }
            i = j + 1;
            continue;
         }
      }

      result += sv[i];
      i++;
   }
   return result;
}


// ###### Locale thousands formatting helper ################################
static std::string formatLocaleNumber(const uintmax_t value,
                                      const bool      isRtl = false)
{
   std::string formatted;
   try {
      static const std::locale environmentLocale("");
      std::ostringstream stringStream;
      stringStream.imbue(environmentLocale);
      stringStream << value;
      formatted = stringStream.str();
   }
   catch(...) {
      formatted = std::to_string(value);
   }
   if(isRtl) {
      return "\u200e" + formatted + "\u200f";
   }
   return formatted;
}


// ###### Memory string formatting helper ####################################
static std::string formatMemoryMiB(const uint64_t bytes,
                                   const bool     isRtl = false)
{
   const uint64_t    mebibytes = bytes / 1048576ULL;
   const std::string number    = formatLocaleNumber(static_cast<uintmax_t>(mebibytes), false);
   const size_t      width     = computeDisplayWidth(number);
   const std::string padding   = (width < 6) ? std::string(6 - width, ' ') : "";

   if(isRtl) {
      return "\u200f" + padding + "\u200e" + number + "\u200f";
   }
   return padding + number;
}


// ###### Fixed-precision floating-point formatting helper ##################
static std::string formatFixedDouble(const double value,
                                     const int    precision)
{
   const double safeValue = std::isfinite(value) ? value : 0.0;
   char buffer[64];
   std::snprintf(buffer, sizeof(buffer), "%.*f", precision, safeValue);
   return buffer;
}


// ###### Percentage string formatting helper ###############################
static std::string formatPercentage5_1(const double percentage,
                                       const bool   isRtl = false)
{
   const std::string number  = formatFixedDouble(percentage, 1);
   const size_t      width   = computeDisplayWidth(number);
   const std::string padding = (width < 5) ? std::string(5 - width, ' ') : "";

   if(isRtl) {
      return "\u200f" + padding + "\u200e" + number + "\u200f";
   }
   return padding + number;
}


// ###### Print banner scripts ##############################################
static void printBanners(const std::vector<std::string>& directories)
{
   for(const auto& directory : directories) {
      std::error_code errorCode;
      if(!std::filesystem::is_directory(directory, errorCode)) {
         continue;
      }

      std::vector<std::string> bannerScripts;
      for(const auto& directoryEntry : std::filesystem::directory_iterator(
             directory,
             std::filesystem::directory_options::follow_directory_symlink,
             errorCode)) {
         if(directoryEntry.is_regular_file(errorCode)) {
            const std::string filename = directoryEntry.path().filename().string();
            if((filename.length() >= 2) &&
               std::isdigit(static_cast<unsigned char>(filename[0])) &&
               std::isdigit(static_cast<unsigned char>(filename[1])) &&
               (filename.back() != '~')) {
               bannerScripts.push_back(directoryEntry.path().generic_string());
            }
         }
      }
      std::sort(bannerScripts.rbegin(), bannerScripts.rend());

      for(const auto& script : bannerScripts) {
#if !defined(_WIN32)
         std::error_code permEc;
         const auto perms = std::filesystem::symlink_status(script, permEc).permissions();
         if(!permEc &&
            ((perms & (std::filesystem::perms::owner_exec |
                       std::filesystem::perms::group_exec |
                       std::filesystem::perms::others_exec)) == std::filesystem::perms::none)) {
            continue;
         }
#endif
         std::cout.flush();
#if !defined(_WIN32)
         if(std::system(script.c_str()) != 0) {
#else
         const std::string command = "bash \"" + script + "\"";
         if(std::system(command.c_str()) != 0) {
#endif
            break;
         }
      }
   }
}


// ###### Add SSH public key fingerprints ###################################
static void addSshKeyFingerprints(const SystemInfo&  systemInfo,
                                  PropertyFormatter& formatter)
{
   const std::string sshKeyList = systemInfo.getString("ssh_key_list");
   if(sshKeyList.empty()) {
      return;
   }

   const bool        isRtl = formatter.isRtl();
   const std::string lrm   = isRtl ? "\u200e" : "";

   std::istringstream stringStream(sshKeyList);
   std::string        keyIndex;
   std::string        sshKeysValue;
   unsigned int       keyNumber = 1;

   while(stringStream >> keyIndex) {
      const std::string fingerprintKey = "ssh_key_fingerprint_" + keyIndex;
      const std::string typeKey        = "ssh_key_type_" + keyIndex;
      const std::string bitsKey        = "ssh_key_bits_" + keyIndex;

      if(systemInfo.exists(fingerprintKey) != SystemInfo::ValueType::Invalid) {
         const std::string fingerprint = systemInfo.getString(fingerprintKey);
         std::string       keyType     = systemInfo.getString(typeKey);
         if(keyType.empty()) {
            keyType = systemInfo.getString("ssh_key_type");
         }
         const uint32_t bits = systemInfo.getUInt32(bitsKey);

         std::string keyInfo;
         if(!keyType.empty()) {
            const std::string typeSuffix = "(" + keyType +
                                           ((bits > 0) ? (" " + std::to_string(bits)) : "") +
                                           ")";
            if(isRtl) {
               keyInfo = "\u200f\u200e" + fingerprint + "\u200e\u200f \u200f\u200e" + typeSuffix + "\u200e";
            }
            else {
               keyInfo = fingerprint + " " + typeSuffix;
            }
         }
         else {
            keyInfo = isRtl ? ("\u200f\u200e" + fingerprint + "\u200e") : fingerprint;
         }

         if(!sshKeysValue.empty()) {
            sshKeysValue += '\n';
         }
         // TRANSLATORS: SSH host key entry:
         // {0} = key index (#1)
         // {1} = fingerprint and key type details
         const std::string sshEntry = formatText(gettext("#{0} {1}"), keyNumber, keyInfo);
         sshKeysValue += lrm + sshEntry;
         keyNumber++;
      }
   }

   if(!sshKeysValue.empty()) {
      // TRANSLATORS: Table row label for SSH host key fingerprints section.
      formatter.add(gettext("SSH Keys:"), sshKeysValue);
   }
}


// ###### Parse test file into SystemInfo entries ###########################
static void loadTestSystemInfo(std::string_view filePath,
                               SystemInfo&      systemInfo)
{
   std::ifstream fileStream{ std::string(filePath) };
   if(!fileStream.is_open()) {
      // TRANSLATORS: Error message when test input file specified via
      // -Y|--test-system-info cannot be found:
      // {0} = file path
      std::cerr << formatText(gettext("ERROR: Unable to find input file {0}!"), filePath) << '\n';
      std::exit(1);
   }

   std::string line;
   while(std::getline(fileStream, line)) {
      if(!line.empty() && (line.back() == '\r')) {
         line.pop_back();
      }
      const auto delimiterPosition = line.find('=');
      if(delimiterPosition == std::string::npos) {
         continue;
      }
      const std::string key   = line.substr(0, delimiterPosition);
      std::string       value = line.substr(delimiterPosition + 1);

      if(value == "(INVALID!)") {
         continue;
      }

      if((value.length() >= 2) && (value.front() == '"') && (value.back() == '"')) {
         systemInfo.addString(key, value.substr(1, value.length() - 2));
      }
      else if((value.find('.') != std::string::npos) ||
              (value.find('e') != std::string::npos) ||
              (value.find('E') != std::string::npos)) {
         char* endPointer = nullptr;
         errno            = 0;
         const double parsedDouble = std::strtod(value.c_str(), &endPointer);
         if((errno != ERANGE) && (endPointer != value.c_str()) && (*endPointer == '\0') &&
            std::isfinite(parsedDouble)) {
            systemInfo.addDouble(key, parsedDouble);
         }
         else {
            systemInfo.addString(key, value);
         }
      }
      else {
         char* endPointer = nullptr;
         errno            = 0;
         const unsigned long long number = std::strtoull(value.c_str(), &endPointer, 10);
         if((errno != ERANGE) && (endPointer != value.c_str()) && (*endPointer == '\0')) {
            if((key.find("mem") != std::string::npos) ||
               (key.find("swap") != std::string::npos) ||
               (key.find("total") != std::string::npos) ||
               (key.find("used") != std::string::npos) ||
               (key.find("available") != std::string::npos) ||
               (number > 0xffffffffull)) {
               systemInfo.addUInt64(key, number);
            }
            else {
               systemInfo.addUInt32(key, static_cast<uint32_t>(number));
            }
         }
         else {
            systemInfo.addString(key, value);
         }
      }
   }
}


// ###### Print formatted system information ################################
static void printSystemInformation(const SystemInfo& systemInfo)
{
   // TRANSLATORS: Text direction: LTR (Left-to-Right) or RTL (Right-to-Left)
   const bool        isRtl = (std::strcmp(gettext("LTR"), "RTL") == 0);
   const std::string rlm   = isRtl ? "\u200f" : "";
   const std::string lrm   = isRtl ? "\u200e" : "";

   PropertyFormatter formatter("   ", { "", "", "" }, "", isRtl);

   // ====== Hostname =======================================================
   // TRANSLATORS: Table row label for system hostname.
   formatter.add(gettext("Host:"), systemInfo.getString("hostname_long"));

   // ====== Uptime =========================================================
   const uint32_t uptimeDays  = systemInfo.getUInt32("uptime_days");
   const uint32_t uptimeHours = systemInfo.getUInt32("uptime_hours");
   const uint32_t uptimeMins  = systemInfo.getUInt32("uptime_mins");
   const uint32_t uptimeSecs  = systemInfo.getUInt32("uptime_secs");

   const std::string uptimeInDays =
      // TRANSLATORS: Number of days in system uptime (singular and plural):
      // {0} = formatted number of days
      formatText(ngettext("{0} day", "{0} days", static_cast<unsigned long>(uptimeDays)),
                 formatLocaleNumber(static_cast<uintmax_t>(uptimeDays), isRtl));

   const std::string uptimeInHours =
      // TRANSLATORS: Number of hours in system uptime (singular and plural):
      // {0} = number of hours
      formatText(ngettext("{0} hour", "{0} hours", static_cast<unsigned long>(uptimeHours)),
                 uptimeHours);

   const std::string uptimeInMinutes =
      // TRANSLATORS: Number of minutes in system uptime (singular and plural):
      // {0} = number of minutes
      formatText(ngettext("{0} minute", "{0} minutes", static_cast<unsigned long>(uptimeMins)),
                 uptimeMins);

   const std::string uptimeInSeconds =
      // TRANSLATORS: Number of seconds in system uptime (singular and plural):
      // {0} = number of seconds
      formatText(ngettext("{0} second", "{0} seconds", static_cast<unsigned long>(uptimeSecs)),
                 uptimeSecs);

   // TRANSLATORS: Plural uptime components:
   // {0} = days
   // {1} = hours
   // {2} = minutes
   // {3} = seconds
   const std::string uptimeValue = formatText(gettext("{0}, {1}, {2}, and {3}"),
                                              uptimeInDays, uptimeInHours, uptimeInMinutes, uptimeInSeconds);
   // TRANSLATORS: Table row label for system uptime.
   formatter.add(gettext("Uptime:"), isolateBidiParentheses(uptimeValue, isRtl));

   // ====== Operating System ===============================================
   std::string osName = systemInfo.getString("os_name");
   if(osName.empty()) {
      // TRANSLATORS: Fallback identifier when operating system name is unknown.
      osName = systemInfo.getString("system_sysname", gettext("Unknown"));
   }

   std::string osRelease = systemInfo.getString("os_version_id");
   if(osRelease.empty()) {
      osRelease = systemInfo.getString("os_version");
   }
   if(osRelease.empty()) {
      osRelease = systemInfo.getString("system_release");
   }

   const std::string codename     = systemInfo.getString("os_version_codename");
   const std::string codeNameText = !codename.empty() ? (" (" + codename + ")") : "";
   const std::string osLabel      = osName + (!osRelease.empty() ? (" " + osRelease) : "") + codeNameText;

   // TRANSLATORS: Table row label for operating system and kernel.
   formatter.add(gettext("Operating System:"),
                 // TRANSLATORS: Operating system details:
                 // {0} = OS distribution, version, and codename
                 // {1} = kernel release
                 formatText(gettext("{0} with kernel {1}"),
                            lrm + osLabel + lrm,
                            lrm + systemInfo.getString("system_release") + lrm));

   // ====== Processor ======================================================
   const uint32_t procs = systemInfo.getUInt32("system_procs");
   const uint32_t users = systemInfo.getUInt32("system_users");
   const uint32_t cores = systemInfo.getUInt32("system_cores");

   const std::string processesString =
      // TRANSLATORS: Number of active processes running on the system (singular and plural):
      // {0} = formatted number of processes
      formatText(ngettext("{0} process", "{0} processes", static_cast<unsigned long>(procs)),
                 formatLocaleNumber(static_cast<uintmax_t>(procs), isRtl));

   const std::string usersString =
      // TRANSLATORS: Number of logged-in users (singular and plural):
      // {0} = formatted number of users
      formatText(ngettext("{0} user", "{0} users", static_cast<unsigned long>(users)),
                 formatLocaleNumber(static_cast<uintmax_t>(users), isRtl));

   const std::string coresString =
      // TRANSLATORS: Number of CPU cores (singular and plural):
      // {0} = formatted number of cores
      formatText(ngettext("{0} core", "{0} cores", static_cast<unsigned long>(cores)),
                 formatLocaleNumber(static_cast<uintmax_t>(cores), isRtl));

   // TRANSLATORS: Processor details:
   // {0} = formatted core count string
   // {1} = CPU machine architecture (e.g. x86_64, aarch64)
   // {2} = formatted processes count string
   // {3} = formatted users count string
   const std::string processorValue = formatText(gettext("{0} ({1}); {2}; {3}"),
                                                 coresString,
                                                 systemInfo.getString("system_machine"),
                                                 processesString,
                                                 usersString);
   // TRANSLATORS: Table row label for processor, process count, and user count.
   formatter.add(gettext("Processor:"), isolateBidiParentheses(processorValue, isRtl));

   // ====== Load ===========================================================
#if !defined(_WIN32)
   const std::string loadValue =
      // TRANSLATORS: System load averages in percent:
      // {0} = 1-minute load average
      // {1} = 5-minute load average
      // {2} = 15-minute load average
      formatText(gettext("{0} % / {1} % / {2} %"),
                 formatFixedDouble(systemInfo.getDouble("system_load_avg1min"), 1),
                 formatFixedDouble(systemInfo.getDouble("system_load_avg5min"), 1),
                 formatFixedDouble(systemInfo.getDouble("system_load_avg15min"), 1));
   // TRANSLATORS: Table row label for system load averages.
   const std::string loadLabel = gettext("Load (1/5/15 min):");
   formatter.add(isolateBidiParentheses(loadLabel, isRtl), loadValue);
#endif

   // ====== Battery ========================================================
   const std::string batteryList = systemInfo.getString("battery_list");
   if(!batteryList.empty()) {
      std::istringstream stringStream(batteryList);
      std::string        batteryIndex;
      std::string        batterySummary;
      unsigned int       batteryNumber = 0;

      while(stringStream >> batteryIndex) {
         batteryNumber++;
         const std::string separator = (batteryNumber > 1) ? " |  " : "";
         const uint32_t status   = systemInfo.getUInt32("battery_" + batteryIndex + "_status");
         const uint32_t capacity = systemInfo.getUInt32("battery_" + batteryIndex + "_capacity");

         // TRANSLATORS: Default battery state when the status cannot be determined.
         std::string      statusString = gettext("unknown");
         std::string_view statusColor  = colors.Inactive;

         switch(status) {
            case 1:
               // TRANSLATORS: Battery status: plugged in but not currently charging.
               statusString = gettext("not charging");
               statusColor  = colors.BatteryNotCharging;
               break;
            case 2:
               // TRANSLATORS: Battery status: currently charging.
               statusString = gettext("charging");
               statusColor  = colors.BatteryCharging;
               break;
            case 3:
               // TRANSLATORS: Battery status: battery is fully charged.
               statusString = gettext("full");
               statusColor  = colors.BatteryFull;
               break;
            case 4:
               // TRANSLATORS: Battery status: running on battery power (discharging).
               statusString = gettext("discharging");
               statusColor  = colors.BatteryDischarging;
               break;
            default:
               break;
         }

         // TRANSLATORS: Battery status entry:
         // {0} = battery number (#1)
         // {1} = charging status (e.g. charging, discharging)
         // {2} = capacity percentage
         const std::string batteryEntry = formatText(gettext("#{0} {1}, {2} %"),
                                                     std::to_string(batteryNumber) + rlm,
                                                     statusString,
                                                     lrm + std::to_string(capacity) + rlm);

         batterySummary += separator;
         batterySummary += statusColor;
         batterySummary += lrm;
         batterySummary += isolateBidiParentheses(batteryEntry, isRtl);
         batterySummary += colors.Basic;
      }
      // TRANSLATORS: Table row label for battery section.
      formatter.add(gettext("Battery:"), batterySummary);
   }

   // ====== Memory =========================================================
   // xgettext: no-c-format
   // TRANSLATORS: Memory usage:
   // {0} = used MiB
   // {1} = total MiB
   // {2} = free/available MiB
   // {3} = free percentage
   const std::string memoryFormat = gettext("{0} MiB of {1} MiB ({2} MiB available: {3} %)");
   const std::string memoryValue =
      formatText(memoryFormat,
                 formatMemoryMiB(systemInfo.getUInt64("system_mem_used"), isRtl),
                 formatMemoryMiB(systemInfo.getUInt64("system_mem_total"), isRtl),
                 formatMemoryMiB(systemInfo.getUInt64("system_mem_free"), isRtl),
                 formatPercentage5_1(systemInfo.getDouble("system_mem_freepct"), isRtl));
   // TRANSLATORS: Table row label for physical RAM utilisation.
   formatter.add(gettext("Used Memory:"), isolateBidiParentheses(memoryValue, isRtl));

   if(systemInfo.getUInt64("system_swap_total") > 0) {
      const std::string swapValue =
         formatText(memoryFormat,
                    formatMemoryMiB(systemInfo.getUInt64("system_swap_used"), isRtl),
                    formatMemoryMiB(systemInfo.getUInt64("system_swap_total"), isRtl),
                    formatMemoryMiB(systemInfo.getUInt64("system_swap_free"), isRtl),
                    formatPercentage5_1(systemInfo.getDouble("system_swap_freepct"), isRtl));
      // TRANSLATORS: Table row label for swap space utilisation.
      formatter.add(gettext("Used Swap:"), isolateBidiParentheses(swapValue, isRtl));
   }
   else {
      // TRANSLATORS: Message displayed when no swap space is configured.
      const std::string noSwapMessage = gettext("no swap available!");
      // TRANSLATORS: Table row label for swap space utilisation.
      formatter.add(gettext("Used Swap:"),
                    colors.Inactive + isolateBidiParentheses(noSwapMessage, isRtl) + colors.Basic);
   }

   // ====== Storage =========================================================
   const std::string diskList = systemInfo.getString("disk_list");
   if(!diskList.empty()) {
      std::istringstream stringStream(diskList);
      std::string        mountPointName;
      std::string        diskSummary;
      bool               isFirstDisk = true;

      while(stringStream >> mountPointName) {
         const std::string mountPoint = (mountPointName == "root") ? "/" : ("/" + mountPointName);
         const std::string separator  = isFirstDisk ? "" : " |  ";
         isFirstDisk = false;

         const std::string pctKey = "disk_" + mountPointName + "_pct";
         if(systemInfo.exists(pctKey) != SystemInfo::ValueType::Invalid) {
            const double     percentage = systemInfo.getDouble(pctKey);
            std::string_view diskColor  = colors.DiskNormal;
            if(percentage >= 95.0) {
               diskColor = colors.Disk95Percent;
            }
            else if(percentage >= 80.0) {
               diskColor = colors.Disk80Percent;
            }

            const std::string diskEntry =
               // TRANSLATORS: Disk partition utilisation:
               // {0} = percentage used
               // {1} = mount point path
               formatText(gettext("{0} % on {1}"),
                          formatFixedDouble(percentage, 0),
                          lrm + mountPoint + rlm);
            diskSummary += separator;
            diskSummary += diskColor;
            diskSummary += diskEntry;
            diskSummary += colors.Basic;
         }
      }
      // TRANSLATORS: Table row label for storage diskspace utilisation.
      formatter.add(gettext("Used Diskspace:"), diskSummary);
   }

   // ====== SSH Key Fingerprints ============================================
   addSshKeyFingerprints(systemInfo, formatter);

   // ====== Network =========================================================
   // TRANSLATORS: Table row label for network interfaces section.
   formatter.addLine(0, gettext("Network:"));

   const std::string netifList = systemInfo.getString("netif_list");
   if(!netifList.empty()) {
      std::istringstream stringStream(netifList);
      std::string        interfaceIndex;

      while(stringStream >> interfaceIndex) {
         const std::string nameKey  = "netif_" + interfaceIndex + "_name";
         const std::string flagsKey = "netif_" + interfaceIndex + "_flags";
         const std::string ipv4Key  = "netif_" + interfaceIndex + "_ipv4";
         const std::string ipv6Key  = "netif_" + interfaceIndex + "_ipv6";

         const bool hasIpv4 = (systemInfo.exists(ipv4Key) != SystemInfo::ValueType::Invalid);
         const bool hasIpv6 = (systemInfo.exists(ipv6Key) != SystemInfo::ValueType::Invalid);

         if(hasIpv4 || hasIpv6) {
            const std::string ifName  = systemInfo.getString(nameKey);
            const std::string ifFlags = systemInfo.getString(flagsKey);
            const bool isUp = (ifFlags.find("<UP>") != std::string::npos);

            const std::string_view colorA = isUp ? colors.Network : colors.Inactive;
            const std::string_view colorP = isUp ? colors.Prefix  : colors.Inactive;

            std::string formattedIpv4;
            if(hasIpv4) {
               std::istringstream ipv4Stream(systemInfo.getString(ipv4Key));
               std::string        ipAddress;
               while(ipv4Stream >> ipAddress) {
                  if(!formattedIpv4.empty()) {
                     formattedIpv4 += "   ";
                  }
                  const auto slashPosition = ipAddress.find('/');
                  if(slashPosition != std::string::npos) {
                     formattedIpv4 += ipAddress.substr(0, slashPosition);
                     formattedIpv4 += colorP;
                     formattedIpv4 += " / ";
                     formattedIpv4 += ipAddress.substr(slashPosition + 1);
                     formattedIpv4 += colorA;
                  }
                  else {
                     formattedIpv4 += ipAddress;
                  }
               }
            }
            else {
               // TRANSLATORS: Displayed when a network interface has no IPv4
               // address configured.
               const std::string noIpv4Message = gettext("(No IPv4)");
               formattedIpv4 = isolateBidiParentheses(noIpv4Message, isRtl);
            }

            std::string networkLabel = std::string(colorA) + ifName + ":";
            std::string networkValue = std::string(colorA) + formattedIpv4;

            if(hasIpv6) {
               std::istringstream ipv6Stream(systemInfo.getString(ipv6Key));
               std::string        ipAddress;
               while(ipv6Stream >> ipAddress) {
                  networkValue += '\n';
                  networkValue += colorA;
                  const auto slashPosition = ipAddress.find('/');
                  if(slashPosition != std::string::npos) {
                     networkValue += ipAddress.substr(0, slashPosition);
                     networkValue += colorP;
                     networkValue += " / ";
                     networkValue += ipAddress.substr(slashPosition + 1);
                     networkValue += colorA;
                  }
                  else {
                     networkValue += ipAddress;
                  }
               }
            }

            formatter.add(1, std::move(networkLabel), std::move(networkValue));
         }
      }
   }

   std::cout << colors.Basic << formatter << colors.None;
}


// ###### Get formatted current timestamp ###################################
static std::string getCurrentTimeString()
{
   const std::time_t now = std::time(nullptr);
   struct tm timeStructure { };
#if defined(_WIN32)
   localtime_s(&timeStructure, &now);
#else
   localtime_r(&now, &timeStructure);
#endif
   char timeBuffer[128];
   std::strftime(timeBuffer, sizeof(timeBuffer), "%c", &timeStructure);
   return timeBuffer;
}


// ###### Add unique value to string vector #################################
void addUnique(std::vector<std::string>& vector,
               const std::string         value)
{
   if(std::find(vector.begin(), vector.end(), value) == vector.end()) {
      vector.push_back(std::move(value));
   }
}


// ###### Version ############################################################
[[noreturn]] static void version()
{
   std::cout << "System-Info " << PROJECT_VERSION << '\n';
   std::exit(0);
}


// ------ BEGIN-OF-USAGE-BLOCK ------
// ###### Usage #############################################################
#define HEADER(s)    "\x1b[4m" << (s) << "\x1b[0m"
#define CMD(s)       "\x1b[1m" << (s) << "\x1b[0m"
#define OPT(s)       "\x1b[1m" s "\x1b[0m"
#define ARG(s)       "\x1b[4m" s "\x1b[0m"
#define SYN(s)       "\x1b[1m" s "\x1b[0m"
#define PIPE         SYN(" | ")
#define ENTRY(s)     "\t" SYN("[") s SYN("]\n")

[[ noreturn ]]
static void usage(const char* program, const int exitCode)
{
   // TRANSLATORS: Text direction: LTR (Left-to-Right) or RTL (Right-to-Left)
   const bool rtl = (std::string(gettext("LTR")) == "RTL");
   const std::string manpage(std::string("\x1b[1m") +
                             std::filesystem::path(program).stem().string() +
                             std::string("\x1b[0m"));
   const std::string homepage((rtl ? std::string("\xe2\x80\x8e") : std::string("")) +
                              std::string("[\x1b[1m\x1b]8;;") +
                              std::string(PROJECT_HOMEPAGE_URL) +
                              "\a" + std::string(PROJECT_HOMEPAGE_URL) + "\a" +
                              std::string("\x1b]8;;\a\x1b[0m]") +
                              (rtl ? std::string("\xe2\x80\x8f") : std::string("")));
   const std::string repository((rtl ? std::string("\xe2\x80\x8e") : std::string("")) +
                                std::string("[\x1b[1m\x1b]8;;") +
                                std::string(PROJECT_SOURCE_URL) +
                                "\a" + std::string(PROJECT_SOURCE_URL) + "\a" +
                                std::string("\x1b]8;;\a\x1b[0m]") +
                                (rtl ? std::string("\xe2\x80\x8f") : std::string("")));

   // TRANSLATORS: Command-line syntax message prefix:
   // "Usage: <program> [options]".
   std::cerr << HEADER(gettext("Usage:")) << "\n"
             << CMD(program) << "\n"
                   ENTRY(OPT("-C") " " ARG("config_file") PIPE OPT("--config") " " ARG("config_file"))
                   ENTRY(OPT("-S") " " ARG("scripts_directory") PIPE OPT("--scripts") " " ARG("scripts_directory"))
                   ENTRY(OPT("-X") " " ARG("date_string") PIPE OPT("--test-date") " " ARG("date_string"))
                   ENTRY(OPT("-Y") " " ARG("input_file") PIPE OPT("--test-system-info") " " ARG("input_file"))
             << CMD(program) << "\n"
                   ENTRY(OPT("-h") PIPE OPT("--help"))
             << CMD(program) << "\n"
                   ENTRY(OPT("-v") PIPE OPT("--version"))
             << "\n"
             // TRANSLATORS: Informational message at the end of usage:
             // {0} = manpage name, {1} = documentation URL, {2} = repository URL
             << formatText(gettext("For further information, see the man page for {0}, read the documentation at {1}, examine the source code at {2}, or consult your favourite LLM."),
                           manpage, homepage, repository) << "\n";
   std::exit(exitCode);
}
// ------ END-OF-USAGE-BLOCK ------


// ###### Main program #######################################################
int main(int argc, char** argv)
{
   // ====== Configure UTF-8 Console on Windows =============================
#if defined(_WIN32)
   SetConsoleCP(CP_UTF8);
   SetConsoleOutputCP(CP_UTF8);
#endif

   // ====== Initialise locale support ======================================
   if(std::setlocale(LC_ALL, "") == nullptr) {
      std::setlocale(LC_ALL, "C.UTF-8");
   }
   try {
      std::locale userLocale("");
      std::cout.imbue(userLocale);
      std::cerr.imbue(userLocale);
   } catch(const std::runtime_error&) {
      try {
         std::locale fallbackLocale("C.UTF-8");
         std::cout.imbue(fallbackLocale);
         std::cerr.imbue(fallbackLocale);
      } catch(const std::runtime_error&) {
         // Defaults to std::locale::classic() if C.UTF-8 is unavailable
      }
   }

   // ====== Initialise i18n support ========================================
#if defined(ENABLE_NLS)
#if !defined(_WIN32)
   const char* textdomaindir     = std::getenv("TEXTDOMAINDIR");
#else
   char*       textdomaindir     = nullptr;
   size_t      textdomaindirsize = 0;
   _dupenv_s(&textdomaindir, &textdomaindirsize, "TEXTDOMAINDIR");
#endif
   bindtextdomain("System-Info",
                  ( ((textdomaindir) && (textdomaindir[0] != 0x00)) ?
                       textdomaindir : PROJECT_LOCALEDIR ));
#if defined(_WIN32)
   if(textdomaindir) {
       free(textdomaindir);
   }
#endif
   bind_textdomain_codeset("System-Info", "UTF-8");
   textdomain("System-Info");
#endif

   std::vector<std::string> scriptDirectories = {
      PROJECT_SYSCONFDIR "/system-info.d"
   };
   addUnique(scriptDirectories, "/usr/local/etc/system-info.d");
#if defined(__linux__)
   addUnique(scriptDirectories, "/home/linuxbrew/.linuxbrew/etc/system-info.d");
#elif defined(__NetBSD__)
   addUnique(scriptDirectories, "/usr/pkg/etc/system-info.d");
#elif defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__sun) || defined(__gnu_hurd__) || defined(_WIN32)
   // No additional directories
#elif defined(__APPLE__)
   addUnique(scriptDirectories, "/opt/homebrew/etc/system-info.d");
#else
#error Missing case!
#endif

   std::string customConfigurationFile;
   std::string testDate;
   std::string testSystemInfoInput;

   static const struct option longOptions[] = {
      { "config",           required_argument, nullptr, 'C' },
      { "scripts",          required_argument, nullptr, 'S' },
      { "test-date",        required_argument, nullptr, 'X' },
      { "test-system-info", required_argument, nullptr, 'Y' },
      { "help",             no_argument,       nullptr, 'h' },
      { "version",          no_argument,       nullptr, 'v' },
      { nullptr,            0,                 nullptr, 0   }
   };

   int option    { 0 };
   int longIndex { 0 };
   while((option = getopt_long(argc, argv, "C:S:X:Y:hv", longOptions, &longIndex)) != -1) {
      switch(option) {
         case 'C':
            customConfigurationFile = optarg;
            break;
         case 'S':
            scriptDirectories = { optarg };
            break;
         case 'X':
            testDate = optarg;
            break;
         case 'Y':
            testSystemInfoInput = optarg;
            break;
         case 'h':
            usage(argv[0], 0);
            break;
         case 'v':
            version();
            break;
         default:
            usage(argv[0], 1);
            break;
      }
   }
   if(optind < argc) {
      usage(argv[0], 1);
   }

#if defined(_WIN32)
   struct WinSockScope {
      WSADATA Data { };
      WinSockScope() { WSAStartup(MAKEWORD(2, 2), &Data); }
      ~WinSockScope() { WSACleanup(); }
   } winSockScope;
#endif

   // ====== Read configuration =============================================
   readConfiguration(customConfigurationFile, scriptDirectories);

   std::string nowString = testDate;
   if(nowString.empty()) {
      nowString = getCurrentTimeString();
   }

   std::cout << '\n'
             // TRANSLATORS: Banner header line displaying the current date and time:
             // {0} = formatted timestamp
             << formatText(gettext("System information on {0}"), nowString)
             << "\n\n";

   printBanners(scriptDirectories);

   try {
      if(testSystemInfoInput.empty()) {
         SystemInfo systemInfo(LSI_COMPATIBILITY_VERSION, SystemInfo::Flags::All);
         printSystemInformation(systemInfo);
      }
      else {
         SystemInfo systemInfo(LSI_COMPATIBILITY_VERSION, 0);
         loadTestSystemInfo(testSystemInfoInput, systemInfo);
         printSystemInformation(systemInfo);
      }
      std::cout.flush();
      if(!std::cout) {
         // TRANSLATORS: Error message when writing to standard output fails.
         std::cerr << gettext("ERROR: Unable to write output!") << '\n';
         return 1;
      }
   }
   catch(const std::exception& exception) {
      // TRANSLATORS: Error message when an unexpected runtime exception occurs:
      // {0} = exception message
      std::cerr << formatText(gettext("ERROR: {0}"), exception.what()) << '\n';
      return 1;
   }

   return 0;
}
