#include "logger.h"
#include <boost/log/core.hpp>
#include <boost/log/expressions.hpp>
#include <boost/log/sinks/text_file_backend.hpp>
#include <boost/log/support/date_time.hpp>
#include <boost/log/utility/setup/common_attributes.hpp>
#include <boost/log/utility/setup/console.hpp>
#include <boost/log/utility/setup/file.hpp>

void init_logger() {
  namespace logging = boost::log;
  namespace keywords = boost::log::keywords;

  // Set up logging to a file
  logging::add_file_log(
      keywords::file_name = "log/server_%Y-%m-%d_%H-%M-%S.log",

      // Start a new file when the current log file reaches 10 MB
      keywords::rotation_size = 10 * 1024 * 1024,

      // Start a new log file every midnight (00:00:00)
      keywords::time_based_rotation =
          boost::log::sinks::file::rotation_at_time_point(0, 0, 0),
      keywords::auto_flush = true,
      keywords::format = (
          // Timestamp
          logging::expressions::stream
          << "["
          << logging::expressions::format_date_time<boost::posix_time::ptime>(
                 "TimeStamp", "%Y-%m-%d %H:%M:%S")

          // Severity level
          << "] ["
          << logging::trivial::severity

          // ThreadID
          << "] ["
          << logging::expressions::attr<
                 boost::log::attributes::current_thread_id::value_type>(
                 "ThreadID")

          // Message
          << "] " << logging::expressions::smessage));

  // Set up logging to the console
  logging::add_console_log(
      std::cout,
      keywords::auto_flush = true,
      keywords::format =
          (logging::expressions::stream
           // Timestamp
           << "["
           << logging::expressions::format_date_time<boost::posix_time::ptime>(
                  "TimeStamp", "%Y-%m-%d %H:%M:%S")

           // Message
           << "] " << logging::trivial::severity << ": "
           << logging::expressions::smessage

           ));

  // Add built in attributes to include common log data
  logging::add_common_attributes();
}
