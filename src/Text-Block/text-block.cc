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
#include <charconv>
#include <climits>
#include <clocale>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <format>
#include <fstream>
#include <getopt.h>
#include <iostream>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
#include <vector>
#include <version>

#if !defined(_WIN32)
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#else
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#include <shellapi.h>
#include <sys/stat.h>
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

static constexpr size_t streamBufferSize = 65536;


// ###### C++20/23 gettext runtime format helper ############################
template<typename... Args>
static std::string formatText(const char*    messageIdentifier,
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


// ###### Format OS errno safely without std::strerror ######################
static std::string systemErrorMessage(const int errorNumber)
{
   if(errorNumber != 0) {
      return std::generic_category().message(errorNumber);
   }
   return std::make_error_code(std::errc::io_error).message();
}


// ###### Convert between UTF-8 strings and std::filesystem::path ###########
static std::filesystem::path pathFromUtf8(std::string_view pathString)
{
#if defined(_WIN32)
   return std::filesystem::path(
      std::u8string_view(reinterpret_cast<const char8_t*>(pathString.data()),
                         pathString.size()));
#else
   return std::filesystem::path(pathString);
#endif
}

static std::string pathToUtf8(const std::filesystem::path& filePath)
{
#if defined(_WIN32)
   const std::u8string u8Str = filePath.u8string();
   return std::string(reinterpret_cast<const char*>(u8Str.data()), u8Str.size());
#else
   return filePath.string();
#endif
}


// ###### Obtain native OS file handle (C++26 + C++23 compatibility) ########
[[maybe_unused]] static auto getNativeFileHandle(std::filebuf& fileBuf) noexcept
{
   assert(fileBuf.is_open());
#if defined(__cpp_lib_fstream_native_handle) && (__cpp_lib_fstream_native_handle >= 202306L)
   // C++26 standard std::basic_filebuf::native_handle():
   return fileBuf.native_handle();
#elif defined(__GLIBCXX__)
   // C++23 compatibility for GNU libstdc++ (GCC and Clang with libstdc++):
   struct FileBufAccessor : std::filebuf {
      static int getFd(std::filebuf& fb) noexcept {
         return (fb.*(&FileBufAccessor::_M_file)).fd();
      }
   };
   const int fd = FileBufAccessor::getFd(fileBuf);
#if defined(_WIN32)
   return (fd >= 0) ? reinterpret_cast<HANDLE>(_get_osfhandle(fd)) : INVALID_HANDLE_VALUE;
#else
   return fd;
#endif
#elif defined(_LIBCPP_VERSION)
   // C++23 compatibility for LLVM libc++ (Clang with -stdlib=libc++):
   // __file_ is private prior to C++26 native_handle(); return invalid sentinel.
   (void)fileBuf;
#if defined(_WIN32)
   return INVALID_HANDLE_VALUE;
#else
   return -1;
#endif
#elif defined(_MSVC_STL_VERSION) || defined(_MSC_VER)
   // C++23 compatibility for MSVC STL (cl and clang-cl):
   // _Myfile is private prior to C++26 native_handle(); return invalid sentinel.
   (void)fileBuf;
   return INVALID_HANDLE_VALUE;
#else
   (void)fileBuf;
   return -1;
#endif
}


// ###### Issue POSIX file access hint if supported #########################
static void adviseFileAccess(std::filebuf& fileBuf,
                             const int     advice) noexcept
{
#if !defined(_WIN32) && defined(POSIX_FADV_SEQUENTIAL)
   if(fileBuf.is_open()) {
      const auto handle = getNativeFileHandle(fileBuf);
      if constexpr (std::is_integral_v<decltype(handle)>) {
         if(handle >= 0) {
            (void)posix_fadvise(handle, 0, 0, advice);
         }
      }
   }
#else
   (void)fileBuf;
   (void)advice;
#endif
}


// ###### Open file stream with a 64 KiB caller-owned stream buffer #########
template<typename StreamType>
static bool openBufferedFileStream(StreamType&                  stream,
                                   std::vector<char>&           buffer,
                                   const std::filesystem::path& filePath,
                                   const std::ios::openmode     mode)
{
   buffer.resize(streamBufferSize);
   const bool preOpenBuffered =
      (stream.rdbuf()->pubsetbuf(buffer.data(),
                                 static_cast<std::streamsize>(buffer.size())) != nullptr);
   errno = 0;
   stream.open(filePath, mode);
   if(!stream.is_open()) {
      return false;
   }
   if(!preOpenBuffered) {
      stream.rdbuf()->pubsetbuf(buffer.data(),
                                static_cast<std::streamsize>(buffer.size()));
   }
   return true;
}


// ###### Parse signed integer arguments safely via <charconv> ##############
static bool parseSignedLongLong(const char* argument, long long& value)
{
   if((argument == nullptr) || (argument[0] == '\0') ||
      (std::isspace(static_cast<unsigned char>(argument[0])) != 0)) {
      return false;
   }

   std::string_view sv(argument);
   if(sv.starts_with('+')) {
      sv.remove_prefix(1);
      if(sv.empty() || sv.starts_with('-')) {
         return false;
      }
   }

   long long parsed = 0;
   const auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), parsed, 10);
   if((ec != std::errc{}) || (ptr != sv.data() + sv.size())) {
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


// ###### Validate printf integer flag/width specification ##################
static bool isValidEnumerateFormatSpec(const char* spec)
{
   if(spec == nullptr) {
      return false;
   }

   const std::string_view sv(spec);
   size_t i = 0;
   while((i < sv.size()) &&
         ((sv[i] == '-') || (sv[i] == '0') || (sv[i] == '\''))) {
      ++i;
   }

   unsigned long width  = 0;
   size_t        digits = 0;
   while((i < sv.size()) &&
         (std::isdigit(static_cast<unsigned char>(sv[i])) != 0)) {
      width = width * 10ul + static_cast<unsigned long>(sv[i] - '0');
      ++digits;
      if((digits > 3) || (width > 256ul)) {
         return false;
      }
      ++i;
   }

   return (i == sv.size());
}


// ###### Read line preserving trailing newline and NUL bytes ###############
static bool readLine(std::istream& inputStream,
                     std::string&  line)
{
   errno = 0;
   if(!std::getline(inputStream, line, '\n')) {
      line.clear();
      return false;
   }
   if(!inputStream.eof()) {
      line.push_back('\n');
   }
   return true;
}


// ###### Text-Block configuration and RAII stream processor ################
struct TextBlockConfig {
   TextBlockMode Mode                = TextBlockMode::Cat;
   int           MinActions          = -1;
   int           MaxActions          = -1;
   std::string   BeginTag;
   std::string   EndTag;
   long long     SelectBegin         = 0;
   long long     SelectEnd           = 0;
   bool          IncludeTags         = false;
   bool          FullTagLines        = false;
   bool          ShowWarnings        = true;
   std::string   EnumerateFormat     = "%06llu";
   std::string   Enumerate1          = "\x1b[36m";
   std::string   Enumerate2          = "\x1b[0m ";
   std::string   HighlightBegin      = "⭐";
   std::string   HighlightEnd        = "🛑";
   std::string   HighlightUnmarked1  = "\x1b[34m";
   std::string   HighlightUnmarked2  = "\x1b[0m";
   std::string   HighlightMarked1    = "\x1b[31m";
   std::string   HighlightMarked2    = "\x1b[0m";
   std::string   InputFileName;
   std::string   OutputFileName;
   bool          OpenOutputAppend    = false;
   bool          OutputDeleteOnError = true;
   bool          InPlaceUpdate       = false;
   std::string   InsertFileName;
};

class TextBlockProcessor {
public:
   explicit TextBlockProcessor(TextBlockConfig config)
      : Config(std::move(config))
   {
   }

   int run();

private:
   struct ExecutionAborted {
      int ExitCode;
   };

   const std::string& activeOutputDisplayName() const;
   int                finalize(int exitCode);
   void               writeToOutputFile(const char* data, size_t length);
   void               writeToOutputFile(std::string_view text) {
      writeToOutputFile(text.data(), text.size());
   }
   long long          countLines(std::istream& stream);
   void               copyInsertFileIntoOutputFile();
   void               processUnmarked(std::string_view text, bool beginOfMarking);
   void               processMarked(std::string_view text, bool endOfMarking);

   TextBlockConfig   Config;
   std::string       OutputTempFileName;

   // Caller-owned 64 KiB buffers MUST precede stream members so they outlive them:
   std::vector<char> InputBuffer;
   std::vector<char> OutputBuffer;
   std::vector<char> InsertBuffer;

   std::ifstream     InputFileStream;
   std::ofstream     OutputFileStream;
   std::ifstream     InsertFileStream;
   std::stringstream InsertMemoryStream { std::ios::in | std::ios::out | std::ios::binary };

   std::istream*     InputStream    = &std::cin;
   std::ostream*     OutputStream   = &std::cout;
   std::istream*     InsertStream   = nullptr;

   bool              OpenInputFile  = false;
   bool              OpenOutputFile = false;
   bool              OpenInsertFile = false;
   bool              InMarkedBlock  = false;

   int               Actions        = 0;
   long long         LineNo         = 0;
};


// ###### Active output path for diagnostics ################################
const std::string& TextBlockProcessor::activeOutputDisplayName() const
{
   static const std::string stdoutLabel("-");
   if(!OutputTempFileName.empty()) {
      return OutputTempFileName;
   }
   if(!Config.OutputFileName.empty()) {
      return Config.OutputFileName;
   }
   return stdoutLabel;
}


// ###### Deterministically close streams and finalize output ###############
int TextBlockProcessor::finalize(int exitCode)
{
   // ====== Close insert file ==============================================
   if(OpenInsertFile) {
      if(InsertFileStream.is_open()) {
         InsertFileStream.close();
      }
      OpenInsertFile = false;
   }
   InsertStream = nullptr;

   // ====== Close input file ===============================================
   if(OpenInputFile) {
      if(InputFileStream.is_open()) {
         InputFileStream.close();
      }
      OpenInputFile = false;
   }
   InputStream = nullptr;

   // ====== Close output file ==============================================
   if(OpenOutputFile) {
      if(OutputFileStream.is_open()) {
         OutputFileStream.clear();
         errno = 0;
         OutputFileStream.close();
         if(OutputFileStream.fail()) {
            const int savedErrno = errno;
            // TRANSLATORS: Error message when closing output file fails:
            // {0} = output file path
            // {1} = system error message (std::strerror)
            std::cerr << formatText("ERROR: Unable to close output file {0}: {1}!",
                                    activeOutputDisplayName(),
                                    systemErrorMessage(savedErrno)) << '\n';
            exitCode = 1;
         }
      }
      if((exitCode == 0) && !OutputTempFileName.empty()) {
         // ------ Restore original file permissions and ownership ----------
#if !defined(_WIN32)
         struct stat fileInfo { };
         if(stat(Config.InputFileName.c_str(), &fileInfo) == 0) {
            const int result = chown(OutputTempFileName.c_str(), fileInfo.st_uid, fileInfo.st_gid);
            (void)result;
            errno = 0;
            if(chmod(OutputTempFileName.c_str(), fileInfo.st_mode & 07777) != 0) {
               const int savedErrno = errno;
               // TRANSLATORS: Warning message when restoring file permissions
               // fails:
               // {0} = input file path
               // {1} = system error message (std::strerror)
               std::cerr << formatText("WARNING: Unable to restore file permissions for {0}: {1}!",
                                       Config.InputFileName,
                                       systemErrorMessage(savedErrno)) << '\n';
            }
         }
#else
         struct _stat fileInfo { };
         const std::filesystem::path inputPath = pathFromUtf8(Config.InputFileName);
         const std::filesystem::path tempPath  = pathFromUtf8(OutputTempFileName);
         if(_wstat(inputPath.c_str(), &fileInfo) == 0) {
            errno = 0;
            if(_wchmod(tempPath.c_str(), fileInfo.st_mode & 07777) != 0) {
               const int savedErrno = errno;
               // TRANSLATORS: Warning message when restoring file permissions
               // fails:
               // {0} = input file path
               // {1} = system error message (std::strerror)
               std::cerr << formatText("WARNING: Unable to restore file permissions for {0}: {1}!",
                                       Config.InputFileName,
                                       systemErrorMessage(savedErrno)) << '\n';
            }
         }
#endif

         // ------ Overwrite original file ----------------------------------
         std::error_code errorCode;
         std::filesystem::rename(pathFromUtf8(OutputTempFileName),
                                 pathFromUtf8(Config.InputFileName),
                                 errorCode);
         if(errorCode) {
            // TRANSLATORS: Error message when renaming temporary file to
            // target input file name fails:
            // {0} = temporary file path
            // {1} = target input file path
            // {2} = system error message (std::strerror)
            std::cerr << formatText("ERROR: Unable to change name of temporary output file from {0} to {1}: {2}!",
                                    OutputTempFileName,
                                    Config.InputFileName,
                                    errorCode.message()) << '\n';
            exitCode = 1;
         }
      }
      if((exitCode != 0) && Config.OutputDeleteOnError) {
         const std::string& brokenFileName = !OutputTempFileName.empty() ?
                                                OutputTempFileName : Config.OutputFileName;
         if(!brokenFileName.empty()) {
            std::error_code errorCode;
            if(!std::filesystem::remove(pathFromUtf8(brokenFileName), errorCode) && errorCode) {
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
   else if((OutputStream == &std::cout) && (exitCode == 0)) {
      errno = 0;
      std::cout.flush();
      if(!std::cout) {
         const int savedErrno = errno;
         // TRANSLATORS: Error message when writing to output file fails:
         // {0} = output file path
         // {1} = system error message (std::strerror)
         std::cerr << formatText("ERROR: Unable to write to output file {0}: {1}!",
                                 activeOutputDisplayName(),
                                 systemErrorMessage(savedErrno)) << '\n';
         exitCode = 1;
      }
   }
   OutputStream = nullptr;

   return exitCode;
}


// ###### Write data to output stream #######################################
void TextBlockProcessor::writeToOutputFile(const char*  data,
                                           const size_t length)
{
   if(length > 0) {
      errno = 0;
      OutputStream->write(data, static_cast<std::streamsize>(length));
      if(!(*OutputStream)) {
         const int savedErrno = errno;
         // TRANSLATORS: Error message when writing to output file fails:
         // {0} = output file path
         // {1} = system error message (std::strerror)
         std::cerr << formatText("ERROR: Unable to write to output file {0}: {1}!",
                                 activeOutputDisplayName(),
                                 systemErrorMessage(savedErrno)) << '\n';
         throw ExecutionAborted{ 1 };
      }
   }
}


// ###### Count lines of input file #########################################
long long TextBlockProcessor::countLines(std::istream& stream)
{
   long long   lines = 0;
   std::string buffer;

   while(readLine(stream, buffer)) {
      lines++;
   }
   if(stream.bad()) {
      const int savedErrno = errno;
      // TRANSLATORS: Error message when reading from input file fails:
      // {0} = system error message (std::strerror)
      std::cerr << formatText("ERROR: Read error: {0}!",
                              systemErrorMessage(savedErrno)) << '\n';
      throw ExecutionAborted{ 1 };
   }
   if(&stream != &std::cin) {
      stream.clear();
      stream.seekg(0, std::ios::beg);
      stream.clear();
   }

   return lines;
}


// ###### Write contents of insert stream ###################################
void TextBlockProcessor::copyInsertFileIntoOutputFile()
{
   assert(InsertStream != nullptr);

   char buffer[streamBufferSize];
   errno = 0;
   while(InsertStream->read(buffer, sizeof(buffer)) || (InsertStream->gcount() > 0)) {
      const size_t bytesRead = static_cast<size_t>(InsertStream->gcount());
      writeToOutputFile(buffer, bytesRead);
      if(InsertStream->eof()) {
         break;
      }
      errno = 0;
   }
   if(InsertStream->bad()) {
      const int savedErrno = errno;
      // TRANSLATORS: Error message when reading from input file fails:
      // {0} = system error message (std::strerror)
      std::cerr << formatText("ERROR: Read error: {0}!",
                              systemErrorMessage(savedErrno)) << '\n';
      throw ExecutionAborted{ 1 };
   }
   if(InsertStream != &std::cin) {
      InsertStream->clear();
      InsertStream->seekg(0, std::ios::beg);
      InsertStream->clear();
   }
}


// ###### Process unmarked text #############################################
void TextBlockProcessor::processUnmarked(std::string_view text,
                                         const bool       beginOfMarking)
{
   assert(InMarkedBlock == false);

   switch(Config.Mode) {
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
                                                Config.EnumerateFormat.c_str(),
                                                static_cast<unsigned long long>(LineNo));
         writeToOutputFile(Config.Enumerate1);
         if(formattedLen > 0) {
            const size_t writeLen =
               (static_cast<size_t>(formattedLen) < sizeof(numberBuffer)) ?
                  static_cast<size_t>(formattedLen) : (sizeof(numberBuffer) - 1);
            writeToOutputFile(numberBuffer, writeLen);
         }
         writeToOutputFile(Config.Enumerate2);
         writeToOutputFile(text);
         break;
      }
      case TextBlockMode::Highlight:
         if(!text.empty()) {
            writeToOutputFile(Config.HighlightUnmarked1);
            writeToOutputFile(text);
            writeToOutputFile(Config.HighlightUnmarked2);
         }
         if(beginOfMarking) {
            writeToOutputFile(Config.HighlightBegin);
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
void TextBlockProcessor::processMarked(std::string_view text,
                                       const bool       endOfMarking)
{
   assert(InMarkedBlock == true);

   switch(Config.Mode) {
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
            writeToOutputFile(Config.HighlightMarked1);
            writeToOutputFile(text);
            writeToOutputFile(Config.HighlightMarked2);
         }
         if(endOfMarking) {
            writeToOutputFile(Config.HighlightEnd);
         }
         break;
      default:
         break;
   }

   if(endOfMarking) {
      InMarkedBlock = false;
   }
}


// ###### Execute Text-Block stream workflow ################################
int TextBlockProcessor::run()
{
#if defined(_WIN32)
   _setmode(_fileno(stdin), _O_BINARY);
   _setmode(_fileno(stdout), _O_BINARY);
#endif

   int exitCode = 0;
   try {
      // ====== Open input file =============================================
      InputStream = &std::cin;
      if(Config.InputFileName == "-") {
         Config.InputFileName.clear();
      }
      if(!Config.InputFileName.empty() && Config.InPlaceUpdate) {
         std::error_code errorCode;
         const auto canonicalPath = std::filesystem::canonical(pathFromUtf8(Config.InputFileName), errorCode);
         if(errorCode) {
            // TRANSLATORS: Error message when resolving canonical path of input
            // file fails during in-place update:
            // {0} = input file path
            // {1} = system error message (std::strerror)
            std::cerr << formatText("ERROR: Unable to resolve absolute path for input file {0}: {1}!",
                                    Config.InputFileName, errorCode.message()) << '\n';
            throw ExecutionAborted{ 1 };
         }
         Config.InputFileName = pathToUtf8(canonicalPath);
      }
      if(!Config.InputFileName.empty()) {
         if(!openBufferedFileStream(InputFileStream, InputBuffer,
                                    pathFromUtf8(Config.InputFileName),
                                    std::ios::in | std::ios::binary)) {
            const int savedErrno = errno;
            // TRANSLATORS: Error message when opening input file fails:
            // {0} = input file path
            // {1} = system error message (std::strerror)
            std::cerr << formatText("ERROR: Unable to open input file {0}: {1}!",
                                    Config.InputFileName,
                                    systemErrorMessage(savedErrno)) << '\n';
            throw ExecutionAborted{ 1 };
         }
         OpenInputFile = true;
         InputStream   = &InputFileStream;

#ifdef POSIX_FADV_SEQUENTIAL
         const int advice = ((Config.SelectBegin >= 0) && (Config.SelectEnd >= 0)) ?
            POSIX_FADV_SEQUENTIAL | POSIX_FADV_WILLNEED | POSIX_FADV_NOREUSE :
            POSIX_FADV_SEQUENTIAL | POSIX_FADV_WILLNEED;
         adviseFileAccess(*InputFileStream.rdbuf(), advice);
#endif
         if((Config.SelectBegin < 0) || (Config.SelectEnd < 0)) {
            const long long totalInputLines = countLines(*InputStream);
            if(Config.SelectBegin < 0) {
               Config.SelectBegin = totalInputLines + Config.SelectBegin + 1;
            }
            if(Config.SelectEnd < 0) {
               Config.SelectEnd = totalInputLines + Config.SelectEnd + 1;
            }
         }
         if(Config.ShowWarnings &&
            ((Config.SelectEnd < Config.SelectBegin) && (Config.SelectEnd != 0))) {
            // TRANSLATORS: Warning message when line selection range is empty or
            // inverted (start line exceeds end line):
            // {0} = start line number
            // {1} = end line number
            std::cerr << formatText("WARNING: Line selection range ({0} — {1}) is not useful. Input file too short?",
                                    Config.SelectBegin, Config.SelectEnd) << '\n';
         }
      }
      else {
         if((Config.SelectBegin < 0) || (Config.SelectEnd < 0)) {
            // TRANSLATORS: Error message when negative line offset is used
            // without a file input source.
            std::cerr << gettext("ERROR: Select from end of file (negative line number) is only possible with input file!") << '\n';
            throw ExecutionAborted{ 1 };
         }
         if(Config.InPlaceUpdate) {
            // TRANSLATORS: Error message when in-place update is requested
            // without specifying an input file.
            std::cerr << gettext("ERROR: In-place update (--in-place|-p) requires an input file (--input/-i)!") << '\n';
            throw ExecutionAborted{ 1 };
         }
      }

      // ====== Open output file ============================================
      OutputStream = &std::cout;
      if(Config.OutputFileName == "-") {
         Config.OutputFileName.clear();
      }
      if(Config.InPlaceUpdate) {
         if(!Config.OutputFileName.empty()) {
            // TRANSLATORS: Error message when in-place update and output file
            // are specified simultaneously.
            std::cerr << gettext("ERROR: In-place update (--in-place|-p) and output file (--output/-o) are mutually exclusive!") << '\n';
            throw ExecutionAborted{ 1 };
         }
         OutputTempFileName = Config.InputFileName + "~";
      }
      if(!Config.OutputFileName.empty() || !OutputTempFileName.empty()) {
         const std::string& destinationFile = !OutputTempFileName.empty() ?
                                                 OutputTempFileName : Config.OutputFileName;
         const std::ios::openmode outputMode =
            std::ios::out | std::ios::binary |
            ((!Config.OpenOutputAppend || Config.InPlaceUpdate) ? std::ios::trunc : std::ios::app);
         if(!openBufferedFileStream(OutputFileStream, OutputBuffer,
                                    pathFromUtf8(destinationFile),
                                    outputMode)) {
            const int savedErrno = errno;
            // TRANSLATORS: Error message when opening or creating output file
            // fails:
            // {0} = output file path
            // {1} = system error message (std::strerror)
            std::cerr << formatText("ERROR: Unable to create output file {0}: {1}!",
                                    destinationFile,
                                    systemErrorMessage(savedErrno)) << '\n';
            throw ExecutionAborted{ 1 };
         }
         OpenOutputFile = true;
         OutputStream   = &OutputFileStream;
#ifdef POSIX_FADV_SEQUENTIAL
         adviseFileAccess(*OutputFileStream.rdbuf(),
                          POSIX_FADV_SEQUENTIAL | POSIX_FADV_NOREUSE);
#endif
      }

      // ====== Open insert file ============================================
      if(Config.InsertFileName == "-") {
         Config.InsertFileName.clear();
         if(!OpenInputFile) {
            // TRANSLATORS: Error message when reading insert content from stdin
            // while main input is also stdin.
            std::cerr << gettext("ERROR: Insert from standard input requires an input file!") << '\n';
            throw ExecutionAborted{ 1 };
         }
         char buffer[streamBufferSize];
         errno = 0;
         while(std::cin.read(buffer, sizeof(buffer)) || (std::cin.gcount() > 0)) {
            InsertMemoryStream.write(buffer, std::cin.gcount());
            if(!InsertMemoryStream) {
               const int savedErrno = errno;
               // TRANSLATORS: Error message when writing stdin to temporary
               // insert file fails:
               // {0} = system error message (std::strerror)
               std::cerr << formatText("ERROR: Failed to write to temporary file: {0}!",
                                       systemErrorMessage(savedErrno)) << '\n';
               throw ExecutionAborted{ 1 };
            }
            if(std::cin.eof()) {
               break;
            }
            errno = 0;
         }
         if(std::cin.bad()) {
            const int savedErrno = errno;
            // TRANSLATORS: Error message when reading from input file fails:
            // {0} = system error message (std::strerror)
            std::cerr << formatText("ERROR: Read error: {0}!",
                                    systemErrorMessage(savedErrno)) << '\n';
            throw ExecutionAborted{ 1 };
         }
         InsertMemoryStream.clear();
         InsertMemoryStream.seekg(0, std::ios::beg);
         InsertStream = &InsertMemoryStream;
      }
      if(!Config.InsertFileName.empty()) {
         if(!openBufferedFileStream(InsertFileStream, InsertBuffer,
                                    pathFromUtf8(Config.InsertFileName),
                                    std::ios::in | std::ios::binary)) {
            const int savedErrno = errno;
            // TRANSLATORS: Error message when opening insert file fails:
            // {0} = insert file path
            // {1} = system error message (std::strerror)
            std::cerr << formatText("ERROR: Unable to open insert file {0}: {1}!",
                                    Config.InsertFileName,
                                    systemErrorMessage(savedErrno)) << '\n';
            throw ExecutionAborted{ 1 };
         }
         OpenInsertFile = true;
         InsertStream   = &InsertFileStream;
#ifdef POSIX_FADV_SEQUENTIAL
         adviseFileAccess(*InsertFileStream.rdbuf(),
                          POSIX_FADV_SEQUENTIAL | POSIX_FADV_WILLNEED);
#endif
      }
      if(InsertStream == nullptr) {
         if((Config.Mode == TextBlockMode::InsertFront) ||
            (Config.Mode == TextBlockMode::InsertBack) ||
            (Config.Mode == TextBlockMode::Replace)) {
            // TRANSLATORS: Error message when an insert or replace mode is
            // selected but no insert file was provided.
            std::cerr << gettext("ERROR: No insert file provided!") << '\n';
            throw ExecutionAborted{ 1 };
         }
      }

      // ====== Read lines from input stream ================================
      LineNo  = 0;
      Actions = 0;
      std::string activeMarker = Config.BeginTag;

      std::string currentLine;
      while(readLine(*InputStream, currentLine)) {
         LineNo++;

         // ====== Tag handling =============================================
         if(!activeMarker.empty()) {
            size_t pointerIndex = 0;
            bool   foundMarker  = false;
            size_t foundIndex   = std::string::npos;

            while(!activeMarker.empty() &&
                  (foundIndex = currentLine.find(activeMarker, pointerIndex)) != std::string::npos) {
               foundMarker = true;

               // ====== Begin marker found =================================
               if(activeMarker == Config.BeginTag) {
                  if(Config.FullTagLines) {
                     size_t nextIndex = foundIndex + Config.BeginTag.size();
                     if(Config.IncludeTags) {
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
                     if(!Config.IncludeTags) {
                        nextIndex += Config.BeginTag.size();
                     }
                     processUnmarked(std::string_view(currentLine).substr(pointerIndex, nextIndex - pointerIndex), true);
                     if(Config.BeginTag == Config.EndTag) {
                        if(Config.IncludeTags) {
                           processMarked(std::string_view(currentLine).substr(nextIndex, Config.BeginTag.size()), true);
                           nextIndex += Config.BeginTag.size();
                        }
                        else {
                           processMarked({}, true);
                        }
                     }
                     pointerIndex = nextIndex;
                  }
                  activeMarker = Config.EndTag;
               }
               // ====== End marker found ===================================
               else {
                  if(Config.FullTagLines) {
                     size_t nextIndex = foundIndex + Config.EndTag.size();
                     if(Config.IncludeTags) {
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
                     if(Config.IncludeTags) {
                        nextIndex += Config.EndTag.size();
                     }
                     processMarked(std::string_view(currentLine).substr(pointerIndex, nextIndex - pointerIndex), true);
                     pointerIndex = nextIndex;
                  }
                  activeMarker = Config.BeginTag;
               }

               // ====== Special case: FullTagLines with multiple markers ===
               if(Config.FullTagLines && foundMarker) {
                  break;
               }
            }

            // ====== No (further) marker found =============================
            if(Config.FullTagLines && foundMarker) {
               if(Config.IncludeTags) {
                  processMarked(std::string_view(currentLine).substr(pointerIndex), activeMarker == Config.BeginTag);
               }
               else {
                  if(Config.BeginTag != Config.EndTag) {
                     processUnmarked(std::string_view(currentLine).substr(pointerIndex), activeMarker == Config.EndTag);
                  }
                  else {
                     processUnmarked(std::string_view(currentLine).substr(pointerIndex), true);
                     processMarked({}, true);
                  }
               }
            }
            else {
               if(activeMarker == Config.BeginTag) {
                  processUnmarked(std::string_view(currentLine).substr(pointerIndex), false);
               }
               else {
                  processMarked(std::string_view(currentLine).substr(pointerIndex), false);
               }
            }
         }
         // ====== Select handling ==========================================
         else if( (Config.SelectBegin > 0) && (LineNo >= Config.SelectBegin) &&
                  ((Config.SelectEnd == 0) || (LineNo <= Config.SelectEnd)) ) {
            if(LineNo == Config.SelectBegin) {
               processUnmarked({}, true);
            }
            processMarked(currentLine, false);
            if(LineNo == Config.SelectEnd) {
               processMarked({}, true);
            }
         }
         // ====== Regular, unmarked line ===================================
         else {
            processUnmarked(currentLine, false);
         }
      }

      if(InputStream->bad()) {
         const int savedErrno = errno;
         // TRANSLATORS: Error message when reading from input file fails:
         // {0} = system error message (std::strerror)
         std::cerr << formatText("ERROR: Read error: {0}!",
                                 systemErrorMessage(savedErrno)) << '\n';
         throw ExecutionAborted{ 1 };
      }

      // ====== Finalize block and validate action bounds ===================
      if(InMarkedBlock) {
         processMarked({}, true);
      }

      const bool success =
         ((Config.MinActions < 0) || (Actions >= Config.MinActions)) &&
         ((Config.MaxActions < 0) || (Actions <= Config.MaxActions));
      if(!success) {
         // TRANSLATORS: Error message when the number of performed actions is
         // outside of configured min/max limits.
         std::cerr << gettext("ERROR: Number of actions outside of set limits (--min-actions/-m/--max-actions/-M)!") << '\n';
         exitCode = 1;
      }
   }
   catch(const ExecutionAborted& aborted) {
      exitCode = aborted.ExitCode;
   }

   return finalize(exitCode);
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
#if defined(_WIN32)
   const char* activeCType = std::setlocale(LC_CTYPE, nullptr);
   if((activeCType == nullptr) ||
      ((std::strstr(activeCType, "UTF-8") == nullptr) &&
       (std::strstr(activeCType, "utf8")  == nullptr) &&
       (std::strstr(activeCType, "65001") == nullptr))) {
      if(std::setlocale(LC_ALL, ".UTF-8") == nullptr) {
         if(std::setlocale(LC_CTYPE, ".UTF-8") == nullptr) {
            std::setlocale(LC_ALL, "C.UTF-8");
         }
      }
   }
#endif
   try {
      const char* activeLocaleName = std::setlocale(LC_ALL, nullptr);
      const std::locale baseLocale((activeLocaleName != nullptr) ? activeLocaleName : "");
      const std::locale userLocale(baseLocale, std::locale::classic(), std::locale::numeric);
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
   TextBlockConfig config;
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
            config.Mode = TextBlockMode::Cat;
            break;
         case '0':
            config.Mode = TextBlockMode::Discard;
            break;
         case 'H':
            config.Mode = TextBlockMode::Highlight;
            break;
         case 'E':
            config.Mode = TextBlockMode::Enumerate;
            break;
         case 'X':
            config.Mode = TextBlockMode::Extract;
            break;
         case 'D':
            config.Mode = TextBlockMode::Remove;
            break;
         case 'F':
            config.Mode           = TextBlockMode::InsertFront;
            config.InsertFileName = optarg;
            break;
         case 'B':
            config.Mode           = TextBlockMode::InsertBack;
            config.InsertFileName = optarg;
            break;
         case 'R':
            config.Mode           = TextBlockMode::Replace;
            config.InsertFileName = optarg;
            break;
         case 'i':
            config.InputFileName  = optarg;
            break;
         case 'o':
            config.OutputFileName = optarg;
            break;
         case 'a':
            config.OpenOutputAppend = true;
            break;
         case 'p':
            config.InPlaceUpdate = true;
            break;
         case 'k':
            config.OutputDeleteOnError = false;
            break;
         case 'm':
            if(!parseNonNegativeInt(optarg, config.MinActions)) {
               // TRANSLATORS: Error message when --min-actions exceeds
               // --max-actions.
               std::cerr << gettext("ERROR: Invalid min/max settings (--min-actions/-m/--max-actions/-M)!") << '\n';
               return 1;
            }
            break;
         case 'M':
            if(!parseNonNegativeInt(optarg, config.MaxActions)) {
               // TRANSLATORS: Error message when --min-actions exceeds
               // --max-actions.
               std::cerr << gettext("ERROR: Invalid min/max settings (--min-actions/-m/--max-actions/-M)!") << '\n';
               return 1;
            }
            break;
         case 's':
            if(optind < argc) {
               if(!parseSignedLongLong(optarg, config.SelectBegin) ||
                  !parseSignedLongLong(argv[optind], config.SelectEnd)) {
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
            config.BeginTag = optarg;
            break;
         case 'e':
            config.EndTag = optarg;
            break;
         case 't':
            config.BeginTag = optarg;
            config.EndTag.clear();
            break;
         case 'x':
            config.IncludeTags = false;
            break;
         case 'y':
            config.IncludeTags = true;
            break;
         case 'f':
            config.FullTagLines = true;
            break;
         case 'g':
            config.FullTagLines = false;
            break;
         case 'q':
            config.ShowWarnings = false;
            break;
         case 0x1000:
            if(!isValidEnumerateFormatSpec(optarg)) {
               // TRANSLATORS: Error message when format string for line
               // numbering contains invalid characters.
               std::cerr << gettext("ERROR: Invalid value for enumeration format (--enumerate-format)!") << '\n';
               return 1;
            }
            config.EnumerateFormat = std::format("%{}llu", optarg);
            break;
         case 0x1001:
            config.Enumerate1 = optarg;
            break;
         case 0x1002:
            config.Enumerate2 = optarg;
            break;
         case 0x2000:
            config.HighlightBegin = optarg;
            break;
         case 0x2001:
            config.HighlightEnd = optarg;
            break;
         case 0x2002:
            config.HighlightUnmarked1 = optarg;
            break;
         case 0x2003:
            config.HighlightUnmarked2 = optarg;
            break;
         case 0x2004:
            config.HighlightMarked1 = optarg;
            break;
         case 0x2005:
            config.HighlightMarked2 = optarg;
            break;
         case 0x2006:
            if(optind + 4 < argc) {
               config.HighlightBegin     = optarg;
               config.HighlightEnd       = argv[optind];
               config.HighlightUnmarked1 = argv[optind + 1];
               config.HighlightUnmarked2 = argv[optind + 2];
               config.HighlightMarked1   = argv[optind + 3];
               config.HighlightMarked2   = argv[optind + 4];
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
   if((config.MaxActions >= 0) && (config.MinActions > config.MaxActions)) {
      // TRANSLATORS: Error message when --min-actions exceeds
      // --max-actions.
      std::cerr << gettext("ERROR: Invalid min/max settings (--min-actions/-m/--max-actions/-M)!") << '\n';
      return 1;
   }
   if(config.EndTag.empty()) {
      config.EndTag = config.BeginTag;
   }
   else if(config.BeginTag.empty()) {
      config.BeginTag = config.EndTag;
   }
   if((!config.BeginTag.empty() || !config.EndTag.empty()) &&
      ((config.SelectBegin != 0) || (config.SelectEnd != 0))) {
      // TRANSLATORS: Error message when line selection and tag matching
      // options are specified together.
      std::cerr << gettext("ERROR: Line selection (--select|-s) and tags (--begin-tag/-b/--end-tag/-e/--tag/-t) are mutually exclusive!") << '\n';
      return 1;
   }

   switch(config.Mode) {
      case TextBlockMode::Cat:
      case TextBlockMode::Discard:
      case TextBlockMode::Enumerate:
         if(config.ShowWarnings && (!config.BeginTag.empty() || !config.EndTag.empty())) {
            // TRANSLATORS: Warning message when begin/end tags are provided
            // in modes that do not support tags (Cat, Discard, Enumerate).
            std::cerr << gettext("WARNING: Begin/end tags (--begin-tag/-b/--end-tag/-e/--tag/-t) have no effect for Cat, Discard, or Enumerate!") << '\n';
         }
         config.BeginTag.clear();
         config.EndTag.clear();
         break;
      case TextBlockMode::Extract:
      case TextBlockMode::Remove:
      case TextBlockMode::Replace:
         if(config.ShowWarnings && !config.BeginTag.empty() &&
            (config.BeginTag == config.EndTag) && !config.IncludeTags) {
            // TRANSLATORS: Warning message when identical begin/end tags
            // are used with excluded tags in Extract, Remove, or Replace
            // mode.
            std::cerr << gettext("WARNING: Identical begin/end tags (--tag/-t) with excluded tags (--exclude-tags/-x) are not useful for Extract, Remove, or Replace!") << '\n';
         }
         break;
      default:
         break;
   }

   TextBlockProcessor processor(std::move(config));
   return processor.run();
}
