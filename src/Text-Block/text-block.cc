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
// Text-Block
// Copyright (C) 2025-2026 by Thomas Dreibholz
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

#if defined(__sun)
#define __EXTENSIONS__ 1
#endif

#include <cassert>
#include <cctype>
#include <cerrno>
#include <climits>
#include <clocale>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <format>
#include <getopt.h>
#include <iostream>
#include <locale>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#if !defined(_WIN32)
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#else
#include <windows.h>
#include <io.h>
#include <shellapi.h>
#include <sys/stat.h>

#define chown(path, uid, gid) (0)
#define chmod _chmod
#endif

#if defined(ENABLE_NLS)
#include <libintl.h>
#else
#define gettext(string)                          (string)
#define ngettext(singular, plural, count)        (((count) == 1) ? (singular) : (plural))
#define bindtextdomain(domain, directory)        (directory)
#define bind_textdomain_codeset(domain, codeset) (codeset)
#define textdomain(domain)                       (domain)
#endif

#include "package-version.h"


enum class TextBlockMode {
   Cat,
   Discard,
   Enumerate,
   Highlight,
   Extract,
   InsertFront,
   InsertBack,
   Replace,
   Remove
};

static TextBlockMode Mode                = TextBlockMode::Cat;
static int           MinActions          = -1;
static int           MaxActions          = -1;
static std::string   BeginTag;
static std::string   EndTag;
static long long     SelectBegin         = 0;
static long long     SelectEnd           = 0;
static long long     TotalInputLines     = -1;
static bool          IncludeTags         = false;
static bool          FullTagLines        = false;
static std::string   EnumerateFormat     = "%06llu";
static std::string   Enumerate1          = "\x1b[36m";
static std::string   Enumerate2          = "\x1b[0m ";
static std::string   HighlightBegin      = "⭐";
static std::string   HighlightEnd        = "🛑";
static std::string   HighlightUnmarked1  = "\x1b[34m";
static std::string   HighlightUnmarked2  = "\x1b[0m";
static std::string   HighlightMarked1    = "\x1b[31m";
static std::string   HighlightMarked2    = "\x1b[0m";
static std::string   InputFileName;
static FILE*         InputFile           = nullptr;
static bool          OpenInputFile       = false;
static std::string   OutputFileName;
static std::string   OutputTempFileName;
static FILE*         OutputFile          = nullptr;
static bool          OpenOutputFile      = false;
static bool          OpenOutputAppend    = false;
static bool          OutputDeleteOnError = true;
static bool          InPlaceUpdate       = false;
static std::string   InsertFileName;
static FILE*         InsertFile          = nullptr;
static bool          OpenInsertFile      = false;
static bool          InMarkedBlock       = false;

static int           Actions             = 0;
static long long     LineNo              = 0;


// ###### C++20 gettext runtime format helper ################################
template<typename... Args>
static std::string formatText(const char* messageIdentifier,
                              const Args&... arguments)
{
   try {
      return std::vformat(gettext(messageIdentifier),
                          std::make_format_args(arguments...));
   }
   catch(const std::format_error&) {
      return gettext(messageIdentifier);
   }
}


// ###### Parse signed integer arguments safely ##############################
static bool parseSignedLongLong(const char* argument, long long& value)
{
   if((argument == nullptr) || (argument[0] == '\0') ||
      (std::isspace(static_cast<unsigned char>(argument[0])) != 0)) {
      return false;
   }

   char* endptr = nullptr;
   errno = 0;
   const long long parsed = std::strtoll(argument, &endptr, 10);
   if((errno == ERANGE) || (endptr == argument) || (*endptr != '\0')) {
      return false;
   }

   value = parsed;
   return true;
}

static bool parseNonNegativeInt(const char* argument, int& value)
{
   long long parsed = 0;
   if(!parseSignedLongLong(argument, parsed) || (parsed < 0) || (parsed > INT_MAX)) {
      return false;
   }
   value = static_cast<int>(parsed);
   return true;
}


// ###### Validate printf integer flag/width specification ###################
static bool isValidEnumerateFormatSpec(const char* spec)
{
   if(spec == nullptr) {
      return false;
   }

   size_t i = 0;
   while((spec[i] == '-') || (spec[i] == '0') || (spec[i] == '\'')) {
      ++i;
   }

   unsigned long width  = 0;
   size_t        digits = 0;
   while(std::isdigit(static_cast<unsigned char>(spec[i])) != 0) {
      width = width * 10ul + static_cast<unsigned long>(spec[i] - '0');
      ++digits;
      if((digits > 3) || (width > 256ul)) {
         return false;
      }
      ++i;
   }

   return (spec[i] == '\0');
}


// ###### Active output path for diagnostics #################################
static const std::string& activeOutputDisplayName()
{
   static const std::string stdoutLabel("-");
   if(!OutputTempFileName.empty()) {
      return OutputTempFileName;
   }
   if(!OutputFileName.empty()) {
      return OutputFileName;
   }
   return stdoutLabel;
}


// ###### Clean up ##########################################################
[[noreturn]] static void cleanUp(int exitCode)
{
   // ====== Close insert file ==============================================
   if(OpenInsertFile) {
      if(InsertFile != nullptr) {
         std::fclose(InsertFile);
      }
      OpenInsertFile = false;
   }
   InsertFile = nullptr;

   // ====== Close input file ===============================================
   if(OpenInputFile) {
      if(InputFile != nullptr) {
         std::fclose(InputFile);
      }
      OpenInputFile = false;
   }
   InputFile = nullptr;

   // ====== Close output file ==============================================
   if(OpenOutputFile) {
      if(OutputFile != nullptr) {
         if(std::fclose(OutputFile) != 0) {
            // TRANSLATORS: Error message when closing output file fails:
            // {0} = output file path
            // {1} = system error message (std::strerror)
            std::cerr << formatText("ERROR: Unable to close output file {0}: {1}!",
                                    activeOutputDisplayName(), std::strerror(errno)) << '\n';
            exitCode = 1;
         }
      }
      if((exitCode == 0) && !OutputTempFileName.empty()) {
         // ------ Restore original file permissions and ownership ----------
         struct stat fileInfo { };
         if(stat(InputFileName.c_str(), &fileInfo) == 0) {
            const int result = chown(OutputTempFileName.c_str(), fileInfo.st_uid, fileInfo.st_gid);
            (void)result;
            if(chmod(OutputTempFileName.c_str(), fileInfo.st_mode & 07777) != 0) {
               // TRANSLATORS: Warning message when restoring file permissions
               // fails:
               // {0} = input file path
               // {1} = system error message (std::strerror)
               std::cerr << formatText("WARNING: Unable to restore file permissions for {0}: {1}!",
                                       InputFileName, std::strerror(errno)) << '\n';
            }
         }

         // ------ Overwrite original file ----------------------------------
         std::error_code errorCode;
         std::filesystem::rename(OutputTempFileName, InputFileName, errorCode);
         if(errorCode) {
            // TRANSLATORS: Error message when renaming temporary file to
            // target input file name fails:
            // {0} = temporary file path
            // {1} = target input file path
            // {2} = system error message (std::strerror)
            std::cerr << formatText("ERROR: Unable to change name of temporary output file from {0} to {1}: {2}!",
                                    OutputTempFileName, InputFileName, errorCode.message()) << '\n';
            exitCode = 1;
         }
      }
      if((exitCode != 0) && OutputDeleteOnError) {
         const std::string& brokenFileName = !OutputTempFileName.empty() ?
                                                OutputTempFileName : OutputFileName;
         if(!brokenFileName.empty()) {
            std::error_code errorCode;
            if(!std::filesystem::remove(brokenFileName, errorCode) && errorCode) {
               // TRANSLATORS: Error message when deleting broken output file
               // fails:
               // {0} = broken file path
               // {1} = system error message (std::strerror)
               std::cerr << formatText("ERROR: Unable to delete broken output file {0}: {1}!",
                                       brokenFileName, errorCode.message()) << '\n';
            }
         }
      }
      OpenOutputFile = false;
   }
   else if((OutputFile == stdout) && (exitCode == 0)) {
      if(std::fflush(stdout) != 0) {
         // TRANSLATORS: Error message when writing to output file fails:
         // {0} = output file path
         // {1} = system error message (std::strerror)
         std::cerr << formatText("ERROR: Unable to write to output file {0}: {1}!",
                                 activeOutputDisplayName(), std::strerror(errno)) << '\n';
         exitCode = 1;
      }
   }
   OutputFile = nullptr;

   std::exit(exitCode);
}


// ###### Write data to output file #########################################
static void writeToOutputFile(const char*  data,
                              const size_t length)
{
   if(length > 0) {
      if(std::fwrite(data, 1, length, OutputFile) < length) {
         // TRANSLATORS: Error message when writing to output file fails:
         // {0} = output file path
         // {1} = system error message (std::strerror)
         std::cerr << formatText("ERROR: Unable to write to output file {0}: {1}!",
                                 activeOutputDisplayName(), std::strerror(errno)) << '\n';
         cleanUp(1);
      }
   }
}

static inline void writeToOutputFile(std::string_view text)
{
   writeToOutputFile(text.data(), text.size());
}


// ###### Read line preserving trailing newline and NUL bytes ###############
static bool readLine(FILE*        inputFile,
                     std::string& line)
{
   line.clear();
   int ch = EOF;
#if !defined(_WIN32)
   while((ch = getc_unlocked(inputFile)) != EOF) {
#else
   while((ch = std::fgetc(inputFile)) != EOF) {
#endif
      line.push_back(static_cast<char>(static_cast<unsigned char>(ch)));
      if(ch == '\n') {
         return true;
      }
   }
   return !line.empty();
}


// ###### Count lines of input file #########################################
static long long countLines(FILE* inputFile)
{
   long long   lines = 0;
   std::string buffer;

   while(readLine(inputFile, buffer)) {
      lines++;
   }
   if(std::ferror(inputFile) != 0) {
      // TRANSLATORS: Error message when reading from input file fails:
      // {0} = system error message (std::strerror)
      std::cerr << formatText("ERROR: Read error: {0}!", std::strerror(errno)) << '\n';
      cleanUp(1);
   }
   if(inputFile != stdin) {
      std::rewind(inputFile);
   }

   return lines;
}


// ###### Write contents of insert file #####################################
static void copyInsertFileIntoOutputFile()
{
   char   buffer[65536];
   size_t bytesRead = 0;
   while((bytesRead = std::fread(buffer, 1, sizeof(buffer), InsertFile)) > 0) {
      writeToOutputFile(buffer, bytesRead);
   }
   if(std::ferror(InsertFile) != 0) {
      // TRANSLATORS: Error message when reading from input file fails:
      // {0} = system error message (std::strerror)
      std::cerr << formatText("ERROR: Read error: {0}!", std::strerror(errno)) << '\n';
      cleanUp(1);
   }
   if(InsertFile != stdin) {
      std::rewind(InsertFile);
   }
}


// ###### Process unmarked text #############################################
static void processUnmarked(std::string_view text,
                            const bool       beginOfMarking)
{
   assert(InMarkedBlock == false);

   switch(Mode) {
      case TextBlockMode::Cat:
      case TextBlockMode::Remove:
      case TextBlockMode::Replace:
         writeToOutputFile(text);
         break;
      case TextBlockMode::InsertFront:
         writeToOutputFile(text);
         if(beginOfMarking) {
            copyInsertFileIntoOutputFile();
         }
         break;
      case TextBlockMode::InsertBack:
         writeToOutputFile(text);
         break;
      case TextBlockMode::Enumerate: {
         char numberBuffer[320];
         const int formattedLen = std::snprintf(numberBuffer, sizeof(numberBuffer),
                                                EnumerateFormat.c_str(),
                                                static_cast<unsigned long long>(LineNo));
         writeToOutputFile(Enumerate1);
         if(formattedLen > 0) {
            const size_t writeLen =
               (static_cast<size_t>(formattedLen) < sizeof(numberBuffer)) ?
                  static_cast<size_t>(formattedLen) : (sizeof(numberBuffer) - 1);
            writeToOutputFile(numberBuffer, writeLen);
         }
         writeToOutputFile(Enumerate2);
         writeToOutputFile(text);
         break;
      }
      case TextBlockMode::Highlight:
         if(!text.empty()) {
            writeToOutputFile(HighlightUnmarked1);
            writeToOutputFile(text);
            writeToOutputFile(HighlightUnmarked2);
         }
         if(beginOfMarking) {
            writeToOutputFile(HighlightBegin);
         }
         break;
      default:
         break;
   }

   if(beginOfMarking) {
      InMarkedBlock = true;
      Actions++;
   }
}


// ###### Process marked text ###############################################
static void processMarked(std::string_view text,
                          const bool       endOfMarking)
{
   assert(InMarkedBlock == true);

   switch(Mode) {
      case TextBlockMode::Extract:
         writeToOutputFile(text);
         break;
      case TextBlockMode::Replace:
         if(endOfMarking) {
            copyInsertFileIntoOutputFile();
         }
         break;
      case TextBlockMode::InsertFront:
         writeToOutputFile(text);
         break;
      case TextBlockMode::InsertBack:
         writeToOutputFile(text);
         if(endOfMarking) {
            copyInsertFileIntoOutputFile();
         }
         break;
      case TextBlockMode::Highlight:
         if(!text.empty()) {
            writeToOutputFile(HighlightMarked1);
            writeToOutputFile(text);
            writeToOutputFile(HighlightMarked2);
         }
         if(endOfMarking) {
            writeToOutputFile(HighlightEnd);
         }
         break;
      default:
         break;
   }

   if(endOfMarking) {
      InMarkedBlock = false;
   }
}


// ###### Version ###########################################################
[[noreturn]] static void version()
{
   std::cout << "text-block " << PROJECT_VERSION << '\n';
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
                   ENTRY(OPT("-C") PIPE OPT("--cat"))
                   ENTRY(ARG("options"))
             << CMD(program) << "\n"
                   ENTRY(OPT("-0") PIPE OPT("--discard"))
                   ENTRY(ARG("options"))
             << CMD(program) << "\n"
                   ENTRY(OPT("-H") PIPE OPT("--highlight"))
                   ENTRY(ARG("options"))
             << CMD(program) << "\n"
                   ENTRY(OPT("-E") PIPE OPT("--enumerate"))
                   ENTRY(ARG("options"))
             << CMD(program) << "\n"
                   ENTRY(OPT("-X") PIPE OPT("--extract"))
                   ENTRY(ARG("options"))
             << CMD(program) << "\n"
                   ENTRY(OPT("-D") PIPE OPT("--delete") PIPE OPT("--remove"))
                   ENTRY(ARG("options"))
             << CMD(program) << "\n"
                   ENTRY(OPT("-F") " " ARG("insert_file") PIPE OPT("--insert-front") " " ARG("insert_file"))
                   ENTRY(ARG("options"))
             << CMD(program) << "\n"
                   ENTRY(OPT("-B") " " ARG("insert_file") PIPE OPT("--insert-back") " " ARG("insert_file"))
                   ENTRY(ARG("options"))
             << CMD(program) << "\n"
                   ENTRY(OPT("-R") " " ARG("insert_file") PIPE OPT("--replace") " " ARG("insert_file"))
                   ENTRY(ARG("options"))
             << CMD(program) << "\n"
                   ENTRY(OPT("-h") PIPE OPT("--help"))
             << CMD(program) << "\n"
                   ENTRY(OPT("-v") PIPE OPT("--version"))
             << CMD("OPTIONS:") << "\n"
                   ENTRY(OPT("-b") " " ARG("begin_tag") PIPE OPT("--begin-tag") " " ARG("begin_tag"))
                   ENTRY(OPT("-e") " " ARG("end_tag") PIPE OPT("--end-tag") " " ARG("end_tag"))
                   ENTRY(OPT("-i") " " ARG("input_file") PIPE OPT("--input") " " ARG("input_file"))
                   ENTRY(OPT("-o") " " ARG("output_file") PIPE OPT("--output") " " ARG("output_file"))
                   ENTRY(OPT("-a") PIPE OPT("--append"))
                   ENTRY(OPT("-p") PIPE OPT("--in-place"))
                   ENTRY(OPT("-k") PIPE OPT("--keep-broken"))
                   ENTRY(OPT("-m") " " ARG("min_actions") PIPE OPT("--min-actions") " " ARG("min_actions"))
                   ENTRY(OPT("-M") " " ARG("max_actions") PIPE OPT("--max-actions") " " ARG("max_actions"))
                   ENTRY(OPT("-s") " " ARG("from_line") " " ARG("to_line") PIPE OPT("--select") " " ARG("from_line") " " ARG("to_line"))
                   ENTRY(OPT("-t") " " ARG("tag") PIPE OPT("--tag") " " ARG("tag"))
                   ENTRY(OPT("-y") PIPE OPT("--include-tags"))
                   ENTRY(OPT("-x") PIPE OPT("--exclude-tags"))
                   ENTRY(OPT("-f") PIPE OPT("--full-tag-lines"))
                   ENTRY(OPT("-g") PIPE OPT("--tags-only"))
                   ENTRY(OPT("-q") PIPE OPT("--suppress-warnings"))
                   ENTRY(OPT("--enumerate-format") " " ARG("format"))
                   ENTRY(OPT("--enumerate-label1") " " ARG("string"))
                   ENTRY(OPT("--enumerate-label2") " " ARG("string"))
                   ENTRY(OPT("--highlight-begin") " " ARG("string"))
                   ENTRY(OPT("--highlight-end") " " ARG("string"))
                   ENTRY(OPT("--highlight-unmarked1") " " ARG("string"))
                   ENTRY(OPT("--highlight-unmarked2") " " ARG("string"))
                   ENTRY(OPT("--highlight-marked1") " " ARG("string"))
                   ENTRY(OPT("--highlight-marked2") " " ARG("string"))
                   ENTRY(OPT("--highlight-param") " " ARG("begin_label") " " ARG("end_label") " " ARG("unmarked1_label") " " ARG("unmarked2_label") " " ARG("marked1_label") " " ARG("marked2_label") PIPE OPT("--highlight-params") " " ARG("begin_label") " " ARG("end_label") " " ARG("unmarked1_label") " " ARG("unmarked2_label") " " ARG("marked1_label") " " ARG("marked2_label"))
             << "\n"
             // TRANSLATORS: Informational message at the end of usage:
             // {0} = manpage name, {1} = documentation URL, {2} = repository URL
             << formatText("For further information, see the man page for {0}, read the documentation at {1}, examine the source code at {2}, or consult your favourite LLM.",
                           manpage, homepage, repository) << "\n";
   std::exit(exitCode);
}
// ------ END-OF-USAGE-BLOCK ------


// ###### Main program ######################################################
int main(int argc, char** argv)
{
#if defined(_WIN32)
   SetConsoleCP(CP_UTF8);
   SetConsoleOutputCP(CP_UTF8);

   std::vector<std::string> argumentStrings;
   std::vector<char*>       argPointers;

   int wideArgc = 0;
   wchar_t** wideArgv = CommandLineToArgvW(GetCommandLineW(), &wideArgc);
   if(wideArgv != nullptr) {
      for(int i = 0; i < wideArgc; ++i) {
         const int length = WideCharToMultiByte(CP_UTF8, 0, wideArgv[i], -1,
                                                nullptr, 0, nullptr, nullptr);
         if(length > 0) {
            std::string buffer(static_cast<size_t>(length), '\0');
            WideCharToMultiByte(CP_UTF8, 0, wideArgv[i], -1,
                                buffer.data(), length, nullptr, nullptr);
            buffer.pop_back();
            argumentStrings.push_back(std::move(buffer));
         }
         else {
            argumentStrings.emplace_back();
         }
      }
      LocalFree(wideArgv);
   }

   argPointers.reserve(argumentStrings.size() + 1);
   for(auto& stringArgument : argumentStrings) {
      argPointers.push_back(stringArgument.data());
   }
   argPointers.push_back(nullptr);

   argc = static_cast<int>(argumentStrings.size());
   argv = argPointers.data();
#endif

   // ====== Initialise locale support ======================================
   if(std::setlocale(LC_ALL, "") == nullptr) {
      std::setlocale(LC_ALL, "C.UTF-8");
   }
   try {
      const std::locale userLocale(std::locale(""), std::locale::classic(), std::locale::numeric);
      std::cout.imbue(userLocale);
      std::cerr.imbue(userLocale);
   } catch(const std::runtime_error&) {
      try {
         const std::locale fallbackLocale(std::locale("C.UTF-8"), std::locale::classic(), std::locale::numeric);
         std::cout.imbue(fallbackLocale);
         std::cerr.imbue(fallbackLocale);
      } catch(const std::runtime_error&) {
         // Defaults to std::locale::classic() if C.UTF-8 is unavailable
      }
   }
   std::setlocale(LC_NUMERIC, "C");

   // ====== Initialise i18n support ========================================
#if defined(ENABLE_NLS)
#if !defined(_WIN32)
   const char* textdomaindir     = std::getenv("TEXTDOMAINDIR");
#else
   char*       textdomaindir     = nullptr;
   size_t      textdomaindirsize = 0;
   _dupenv_s(&textdomaindir, &textdomaindirsize, "TEXTDOMAINDIR");
#endif
   bindtextdomain("text-block",
                  ( ((textdomaindir != nullptr) && (textdomaindir[0] != '\0')) ?
                       textdomaindir : PROJECT_LOCALEDIR ));
#if defined(_WIN32)
   if(textdomaindir != nullptr) {
      free(textdomaindir);
   }
#endif
   bind_textdomain_codeset("text-block", "UTF-8");
   textdomain("text-block");
#endif

   // ====== Handle arguments ===============================================
   bool showWarnings = true;
   static const struct option longOptions[] = {
      { "cat",                 no_argument,       nullptr, 'C' },
      { "discard",             no_argument,       nullptr, '0' },
      { "highlight",           no_argument,       nullptr, 'H' },
      { "enumerate",           no_argument,       nullptr, 'E' },
      { "extract",             no_argument,       nullptr, 'X' },
      { "delete",              no_argument,       nullptr, 'D' },
      { "remove",              no_argument,       nullptr, 'D' },
      { "insert-front",        required_argument, nullptr, 'F' },
      { "insert-back",         required_argument, nullptr, 'B' },
      { "replace",             required_argument, nullptr, 'R' },

      { "input",               required_argument, nullptr, 'i' },
      { "output",              required_argument, nullptr, 'o' },
      { "append",              no_argument,       nullptr, 'a' },
      { "in-place",            no_argument,       nullptr, 'p' },
      { "keep-broken",         no_argument,       nullptr, 'k' },
      { "min-actions",         required_argument, nullptr, 'm' },
      { "max-actions",         required_argument, nullptr, 'M' },

      { "select",              required_argument, nullptr, 's' },
      { "begin-tag",           required_argument, nullptr, 'b' },
      { "end-tag",             required_argument, nullptr, 'e' },
      { "tag",                 required_argument, nullptr, 't' },
      { "exclude-tags",        no_argument,       nullptr, 'x' },
      { "include-tags",        no_argument,       nullptr, 'y' },
      { "full-tag-lines",      no_argument,       nullptr, 'f' },
      { "tags-only",           no_argument,       nullptr, 'g' },

      { "enumerate-format",    required_argument, nullptr, 0x1000 },
      { "enumerate-label1",    required_argument, nullptr, 0x1001 },
      { "enumerate-label2",    required_argument, nullptr, 0x1002 },
      { "highlight-begin",     required_argument, nullptr, 0x2000 },
      { "highlight-end",       required_argument, nullptr, 0x2001 },
      { "highlight-unmarked1", required_argument, nullptr, 0x2002 },
      { "highlight-unmarked2", required_argument, nullptr, 0x2003 },
      { "highlight-marked1",   required_argument, nullptr, 0x2004 },
      { "highlight-marked2",   required_argument, nullptr, 0x2005 },
      { "highlight-param",     required_argument, nullptr, 0x2006 },
      { "highlight-params",    required_argument, nullptr, 0x2006 },

      { "suppress-warnings",   no_argument,       nullptr, 'q' },
      { "help",                no_argument,       nullptr, 'h' },
      { "version",             no_argument,       nullptr, 'v' },
      { nullptr,               0,                 nullptr, 0   }
   };

   int option    { 0 };
   int longIndex { 0 };
   while((option = getopt_long(argc, argv, "C0HEXDF:B:R:i:o:apkm:M:b:e:t:s:xyfgqhv", longOptions, &longIndex)) != -1) {
      switch(option) {
         case 'C':
            Mode = TextBlockMode::Cat;
            break;
         case '0':
            Mode = TextBlockMode::Discard;
            break;
         case 'H':
            Mode = TextBlockMode::Highlight;
            break;
         case 'E':
            Mode = TextBlockMode::Enumerate;
            break;
         case 'X':
            Mode = TextBlockMode::Extract;
            break;
         case 'D':
            Mode = TextBlockMode::Remove;
            break;
         case 'F':
            Mode           = TextBlockMode::InsertFront;
            InsertFileName = optarg;
            break;
         case 'B':
            Mode           = TextBlockMode::InsertBack;
            InsertFileName = optarg;
            break;
         case 'R':
            Mode           = TextBlockMode::Replace;
            InsertFileName = optarg;
            break;
         case 'i':
            InputFileName  = optarg;
            break;
         case 'o':
            OutputFileName = optarg;
            break;
         case 'a':
            OpenOutputAppend = true;
            break;
         case 'p':
            InPlaceUpdate = true;
            break;
         case 'k':
            OutputDeleteOnError = false;
            break;
         case 'm':
            if(!parseNonNegativeInt(optarg, MinActions)) {
               // TRANSLATORS: Error message when --min-actions exceeds
               // --max-actions.
               std::cerr << gettext("ERROR: Invalid min/max settings (--min-actions/-m/--max-actions/-M)!") << '\n';
               return 1;
            }
            break;
         case 'M':
            if(!parseNonNegativeInt(optarg, MaxActions)) {
               // TRANSLATORS: Error message when --min-actions exceeds
               // --max-actions.
               std::cerr << gettext("ERROR: Invalid min/max settings (--min-actions/-m/--max-actions/-M)!") << '\n';
               return 1;
            }
            break;
         case 's':
            if(optind < argc) {
               if(!parseSignedLongLong(optarg, SelectBegin) ||
                  !parseSignedLongLong(argv[optind], SelectEnd)) {
                  usage(argv[0], 1);
               }
               optind++;
            }
            else {
               // TRANSLATORS: Error message when line selection (--select|-s)
               // is missing the to_line parameter.
               std::cerr << gettext("ERROR: Too few arguments for line selection (--select|-s)!") << '\n';
               return 1;
            }
            break;
         case 'b':
            BeginTag = optarg;
            break;
         case 'e':
            EndTag = optarg;
            break;
         case 't':
            BeginTag = optarg;
            EndTag.clear();
            break;
         case 'x':
            IncludeTags = false;
            break;
         case 'y':
            IncludeTags = true;
            break;
         case 'f':
            FullTagLines = true;
            break;
         case 'g':
            FullTagLines = false;
            break;
         case 'q':
            showWarnings = false;
            break;
         case 0x1000:
            if(!isValidEnumerateFormatSpec(optarg)) {
               // TRANSLATORS: Error message when format string for line
               // numbering contains invalid characters.
               std::cerr << gettext("ERROR: Invalid value for enumeration format (--enumerate-format)!") << '\n';
               return 1;
            }
            EnumerateFormat = std::format("%{}llu", optarg);
            break;
         case 0x1001:
            Enumerate1 = optarg;
            break;
         case 0x1002:
            Enumerate2 = optarg;
            break;
         case 0x2000:
            HighlightBegin = optarg;
            break;
         case 0x2001:
            HighlightEnd = optarg;
            break;
         case 0x2002:
            HighlightUnmarked1 = optarg;
            break;
         case 0x2003:
            HighlightUnmarked2 = optarg;
            break;
         case 0x2004:
            HighlightMarked1 = optarg;
            break;
         case 0x2005:
            HighlightMarked2 = optarg;
            break;
         case 0x2006:
            if(optind + 4 < argc) {
               HighlightBegin     = optarg;
               HighlightEnd       = argv[optind];
               HighlightUnmarked1 = argv[optind + 1];
               HighlightUnmarked2 = argv[optind + 2];
               HighlightMarked1   = argv[optind + 3];
               HighlightMarked2   = argv[optind + 4];
               optind += 5;
            }
            else {
               // TRANSLATORS: Error message when --highlight-params is given
               // fewer than the required 6 arguments.
               std::cerr << gettext("ERROR: Too few arguments for highlight parameters (--highlight-params)!") << '\n';
               return 1;
            }
            break;
         case 'v':
            version();
            break;
         case 'h':
         case '?':
            usage(argv[0], (option == 'h') ? 0 : 1);
            break;
         default:
            std::cerr << "INTERNAL ERROR: Unhandled option!\n";
            return 1;
      }
   }
   if(optind < argc) {
      usage(argv[0], 1);
   }

   // ====== Check parameters ===============================================
   if((MaxActions >= 0) && (MinActions > MaxActions)) {
      // TRANSLATORS: Error message when --min-actions exceeds
      // --max-actions.
      std::cerr << gettext("ERROR: Invalid min/max settings (--min-actions/-m/--max-actions/-M)!") << '\n';
      return 1;
   }
   if(EndTag.empty()) {
      EndTag = BeginTag;
   }
   else if(BeginTag.empty()) {
      BeginTag = EndTag;
   }
   if((!BeginTag.empty() || !EndTag.empty()) && ((SelectBegin != 0) || (SelectEnd != 0))) {
      // TRANSLATORS: Error message when line selection and tag matching
      // options are specified together.
      std::cerr << gettext("ERROR: Line selection (--select|-s) and tags (--begin-tag/-b/--end-tag/-e/--tag/-t) are mutually exclusive!") << '\n';
      return 1;
   }

   switch(Mode) {
      case TextBlockMode::Cat:
      case TextBlockMode::Discard:
      case TextBlockMode::Enumerate:
         if(showWarnings && (!BeginTag.empty() || !EndTag.empty())) {
            // TRANSLATORS: Warning message when begin/end tags are provided
            // in modes that do not support tags (Cat, Discard, Enumerate).
            std::cerr << gettext("WARNING: Begin/end tags (--begin-tag/-b/--end-tag/-e/--tag/-t) have no effect for Cat, Discard, or Enumerate!") << '\n';
         }
         BeginTag.clear();
         EndTag.clear();
         break;
      case TextBlockMode::Extract:
      case TextBlockMode::Remove:
      case TextBlockMode::Replace:
         if(showWarnings && !BeginTag.empty() && (BeginTag == EndTag) && !IncludeTags) {
            // TRANSLATORS: Warning message when identical begin/end tags
            // are used with excluded tags in Extract, Remove, or Replace
            // mode.
            std::cerr << gettext("WARNING: Identical begin/end tags (--tag/-t) with excluded tags (--exclude-tags/-x) are not useful for Extract, Remove, or Replace!") << '\n';
         }
         break;
      default:
         break;
   }

   // ====== Open input file ================================================
   InputFile = stdin;
   if(InputFileName == "-") {
      InputFileName.clear();
   }
   if(!InputFileName.empty() && InPlaceUpdate) {
      std::error_code errorCode;
      const auto canonicalPath = std::filesystem::canonical(InputFileName, errorCode);
      if(errorCode) {
         // TRANSLATORS: Error message when resolving canonical path of input
         // file fails during in-place update:
         // {0} = input file path
         // {1} = system error message (std::strerror)
         std::cerr << formatText("ERROR: Unable to resolve absolute path for input file {0}: {1}!",
                                 InputFileName, errorCode.message()) << '\n';
         cleanUp(1);
      }
      InputFileName = canonicalPath.string();
   }
   if(!InputFileName.empty()) {
      InputFile = std::fopen(InputFileName.c_str(), "r");
      if(InputFile == nullptr) {
         // TRANSLATORS: Error message when opening input file fails:
         // {0} = input file path
         // {1} = system error message (std::strerror)
         std::cerr << formatText("ERROR: Unable to open input file {0}: {1}!",
                                 InputFileName, std::strerror(errno)) << '\n';
         cleanUp(1);
      }
      OpenInputFile = true;
#ifdef POSIX_FADV_SEQUENTIAL
      const int advice = ((SelectBegin >= 0) && (SelectEnd >= 0)) ?
         POSIX_FADV_SEQUENTIAL | POSIX_FADV_WILLNEED | POSIX_FADV_NOREUSE :
         POSIX_FADV_SEQUENTIAL | POSIX_FADV_WILLNEED;
      posix_fadvise(fileno(InputFile), 0, 0, advice);
#endif
      TotalInputLines = countLines(InputFile);
      if(SelectBegin < 0) {
         SelectBegin = TotalInputLines + SelectBegin + 1;
      }
      if(SelectEnd < 0) {
         SelectEnd = TotalInputLines + SelectEnd + 1;
      }
      if(showWarnings && ((SelectEnd < SelectBegin) && (SelectEnd != 0))) {
         // TRANSLATORS: Warning message when line selection range is empty or
         // inverted (start line exceeds end line):
         // {0} = start line number
         // {1} = end line number
         std::cerr << formatText("WARNING: Line selection range ({0} — {1}) is not useful. Input file too short?",
                                 SelectBegin, SelectEnd) << '\n';
      }
   }
   else {
      if((SelectBegin < 0) || (SelectEnd < 0)) {
         // TRANSLATORS: Error message when negative line offset is used
         // without a file input source.
         std::cerr << gettext("ERROR: Select from end of file (negative line number) is only possible with input file!") << '\n';
         cleanUp(1);
      }
      if(InPlaceUpdate) {
         // TRANSLATORS: Error message when in-place update is requested
         // without specifying an input file.
         std::cerr << gettext("ERROR: In-place update (--in-place|-p) requires an input file (--input/-i)!") << '\n';
         cleanUp(1);
      }
   }

   // ====== Open output file ===============================================
   OutputFile = stdout;
   if(OutputFileName == "-") {
      OutputFileName.clear();
   }
   if(InPlaceUpdate) {
      if(!OutputFileName.empty()) {
         // TRANSLATORS: Error message when in-place update and output file
         // are specified simultaneously.
         std::cerr << gettext("ERROR: In-place update (--in-place|-p) and output file (--output/-o) are mutually exclusive!") << '\n';
         cleanUp(1);
      }
      OutputTempFileName = InputFileName + "~";
   }
   if(!OutputFileName.empty() || !OutputTempFileName.empty()) {
      const std::string& destinationFile = !OutputTempFileName.empty() ?
                                              OutputTempFileName : OutputFileName;
      OutputFile = std::fopen(destinationFile.c_str(),
                              (!OpenOutputAppend || InPlaceUpdate) ? "w" : "a");
      if(OutputFile == nullptr) {
         // TRANSLATORS: Error message when opening or creating output file
         // fails:
         // {0} = output file path
         // {1} = system error message (std::strerror)
         std::cerr << formatText("ERROR: Unable to create output file {0}: {1}!",
                                 destinationFile, std::strerror(errno)) << '\n';
         cleanUp(1);
      }
      OpenOutputFile = true;
#ifdef POSIX_FADV_SEQUENTIAL
      posix_fadvise(fileno(OutputFile), 0, 0, POSIX_FADV_SEQUENTIAL | POSIX_FADV_NOREUSE);
#endif
   }

   // ====== Open insert file ===============================================
   if(InsertFileName == "-") {
      InsertFileName.clear();
      if(InputFile == stdin) {
         // TRANSLATORS: Error message when reading insert content from stdin
         // while main input is also stdin.
         std::cerr << gettext("ERROR: Insert from standard input requires an input file!") << '\n';
         cleanUp(1);
      }
      InsertFile = std::tmpfile();
      if(InsertFile == nullptr) {
         // TRANSLATORS: Error message when creating temporary buffer file for
         // insertion fails:
         // {0} = system error message (std::strerror)
         std::cerr << formatText("ERROR: Unable to create temporary file for insertion: {0}!",
                                 std::strerror(errno)) << '\n';
         cleanUp(1);
      }
      char   buffer[65536];
      size_t bytesRead = 0;
      while((bytesRead = std::fread(buffer, 1, sizeof(buffer), stdin)) > 0) {
         if(std::fwrite(buffer, 1, bytesRead, InsertFile) < bytesRead) {
            // TRANSLATORS: Error message when writing stdin to temporary
            // insert file fails:
            // {0} = system error message (std::strerror)
            std::cerr << formatText("ERROR: Failed to write to temporary file: {0}!",
                                    std::strerror(errno)) << '\n';
            cleanUp(1);
         }
      }
      if(std::ferror(stdin) != 0) {
         // TRANSLATORS: Error message when reading from input file fails:
         // {0} = system error message (std::strerror)
         std::cerr << formatText("ERROR: Read error: {0}!", std::strerror(errno)) << '\n';
         cleanUp(1);
      }
      std::rewind(InsertFile);
      OpenInsertFile = true;
   }
   if(!InsertFileName.empty()) {
      InsertFile = std::fopen(InsertFileName.c_str(), "r");
      if(InsertFile == nullptr) {
         // TRANSLATORS: Error message when opening insert file fails:
         // {0} = insert file path
         // {1} = system error message (std::strerror)
         std::cerr << formatText("ERROR: Unable to open insert file {0}: {1}!",
                                 InsertFileName, std::strerror(errno)) << '\n';
         cleanUp(1);
      }
      OpenInsertFile = true;
   }
   if(InsertFile != nullptr) {
#ifdef POSIX_FADV_SEQUENTIAL
      posix_fadvise(fileno(InsertFile), 0, 0, POSIX_FADV_SEQUENTIAL | POSIX_FADV_WILLNEED);
#endif
   }
   else {
      if((Mode == TextBlockMode::InsertFront) ||
         (Mode == TextBlockMode::InsertBack) ||
         (Mode == TextBlockMode::Replace)) {
         // TRANSLATORS: Error message when an insert or replace mode is
         // selected but no insert file was provided.
         std::cerr << gettext("ERROR: No insert file provided!") << '\n';
         cleanUp(1);
      }
   }

   // ====== Read lines from input file =====================================
   LineNo  = 0;
   Actions = 0;
   std::string activeMarker = BeginTag;

   std::string currentLine;
   while(readLine(InputFile, currentLine)) {
      LineNo++;

      // ====== Tag handling ================================================
      if(!activeMarker.empty()) {
         size_t pointerIndex = 0;
         bool   foundMarker  = false;
         size_t foundIndex   = std::string::npos;

         while(!activeMarker.empty() &&
               (foundIndex = currentLine.find(activeMarker, pointerIndex)) != std::string::npos) {
            foundMarker = true;

            // ====== Begin marker found ====================================
            if(activeMarker == BeginTag) {
               if(FullTagLines) {
                  size_t nextIndex = foundIndex + BeginTag.size();
                  if(IncludeTags) {
                     processUnmarked({}, true);
                     processMarked(std::string_view(currentLine).substr(pointerIndex, nextIndex - pointerIndex), false);
                  }
                  else {
                     processUnmarked(std::string_view(currentLine).substr(pointerIndex, nextIndex - pointerIndex), false);
                  }
                  pointerIndex = nextIndex;
               }
               else {
                  size_t nextIndex = foundIndex;
                  if(!IncludeTags) {
                     nextIndex += BeginTag.size();
                  }
                  processUnmarked(std::string_view(currentLine).substr(pointerIndex, nextIndex - pointerIndex), true);
                  if(BeginTag == EndTag) {
                     if(IncludeTags) {
                        processMarked(std::string_view(currentLine).substr(nextIndex, BeginTag.size()), true);
                        nextIndex += BeginTag.size();
                     }
                     else {
                        processMarked({}, true);
                     }
                  }
                  pointerIndex = nextIndex;
               }
               activeMarker = EndTag;
            }
            // ====== End marker found ======================================
            else {
               if(FullTagLines) {
                  size_t nextIndex = foundIndex + EndTag.size();
                  if(IncludeTags) {
                     processMarked(std::string_view(currentLine).substr(pointerIndex, nextIndex - pointerIndex), false);
                  }
                  else {
                     processMarked({}, true);
                     processUnmarked(std::string_view(currentLine).substr(pointerIndex, nextIndex - pointerIndex), false);
                  }
                  pointerIndex = nextIndex;
               }
               else {
                  size_t nextIndex = foundIndex;
                  if(IncludeTags) {
                     nextIndex += EndTag.size();
                  }
                  processMarked(std::string_view(currentLine).substr(pointerIndex, nextIndex - pointerIndex), true);
                  pointerIndex = nextIndex;
               }
               activeMarker = BeginTag;
            }

            // ====== Special case: FullTagLines with multiple markers ======
            if(FullTagLines && foundMarker) {
               break;
            }
         }

         // ====== No (further) marker found ================================
         if(FullTagLines && foundMarker) {
            if(IncludeTags) {
               processMarked(std::string_view(currentLine).substr(pointerIndex), activeMarker == BeginTag);
            }
            else {
               if(BeginTag != EndTag) {
                  processUnmarked(std::string_view(currentLine).substr(pointerIndex), activeMarker == EndTag);
               }
               else {
                  processUnmarked(std::string_view(currentLine).substr(pointerIndex), true);
                  processMarked({}, true);
               }
            }
         }
         else {
            if(activeMarker == BeginTag) {
               processUnmarked(std::string_view(currentLine).substr(pointerIndex), false);
            }
            else {
               processMarked(std::string_view(currentLine).substr(pointerIndex), false);
            }
         }
      }
      // ====== Select handling =============================================
      else if( (SelectBegin > 0) && (LineNo >= SelectBegin) &&
               ((SelectEnd == 0) || (LineNo <= SelectEnd)) ) {
         if(LineNo == SelectBegin) {
            processUnmarked({}, true);
         }
         processMarked(currentLine, false);
         if(LineNo == SelectEnd) {
            processMarked({}, true);
         }
      }
      // ====== Regular, unmarked line ======================================
      else {
         processUnmarked(currentLine, false);
      }
   }

   if(std::ferror(InputFile) != 0) {
      // TRANSLATORS: Error message when reading from input file fails:
      // {0} = system error message (std::strerror)
      std::cerr << formatText("ERROR: Read error: {0}!", std::strerror(errno)) << '\n';
      cleanUp(1);
   }

   // ====== Clean up =======================================================
   if(InMarkedBlock) {
      processMarked({}, true);
   }

   const bool success =
      ((MinActions < 0) || (Actions >= MinActions)) &&
      ((MaxActions < 0) || (Actions <= MaxActions));
   if(!success) {
      // TRANSLATORS: Error message when the number of performed actions is
      // outside of configured min/max limits.
      std::cerr << gettext("ERROR: Number of actions outside of set limits (--min-actions/-m/--max-actions/-M)!") << '\n';
   }

   cleanUp(success ? 0 : 1);
}
