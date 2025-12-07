// An nginx config file parser.
//
// See:
//   http://wiki.nginx.org/Configuration
//   http://blog.martinfjordvald.com/2010/07/nginx-primer/
//
// How Nginx does it:
//   http://lxr.nginx.org/source/src/core/ngx_conf_file.c

// -----------------------------------------------------------------------------
// config_parser.cc
//
// Minimal nginx-like configuration parser.
//
// High level:
//   - Tokenizer (ParseToken) scans a character stream into token types:
//       START, NORMAL, QUOTED_STRING, START_BLOCK('{'), END_BLOCK('}'),
//       COMMENT('# ... \n'), STATEMENT_END(';'), EOF, ERROR.
//   - Parser (Parse) consumes tokens with a small state machine and a stack
//     of NginxConfig blocks, building a tree of NginxConfigStatement nodes.
//   - ToString on NginxConfig / NginxConfigStatement re-serializes the tree.
//
// Grammar (simplified):
//   statement     := tokens ';' | tokens '{' block '}'
//   tokens        := token { token }
//   token         := NORMAL | QUOTED_STRING
//   block         := { statement }
//   comment       := '#' <until end-of-line> (ignored by parser)
//
// Tokenization notes:
//   - Whitespace separates tokens; ';', '{', '}' are significant tokens.
//   - QUOTED_STRING supports both "double" and 'single' quotes with backslash
//     escapes for \n, \t, \r, the quote character itself, and backslash.
//   - Comments start with '#' and continue to end of line; they are skipped.
//   - Unterminated quotes yield TOKEN_TYPE_ERROR.
//   - After closing a quote, a following whitespace terminates the token.
//
// Parsing strategy:
//   - Uses a stack of NginxConfig* to manage nested blocks. When encountering
//     START_BLOCK after a sequence of tokens, a new child block is created and
//     pushed; END_BLOCK pops the stack.
//   - Valid transitions are enforced via last_token_type; invalid sequences
//     (e.g., stray '}', double ';', empty statement) are reported as errors.
//   - On EOF, success requires the parser to be back at the root (stack size 1)
//     and the last token to end cleanly (STATEMENT_END, END_BLOCK, or START).
//
// Error handling:
//   - Any illegal transition or malformed tokenization prints a diagnostic
//     to stderr indicating the last and current token types, and returns false.
//   - File-based Parse(const char*) opens the file, delegates to stream Parse,
//     and reports open/parse failures to stderr.
//
// Limitations / Intentional simplicity:
//   - No include directives, variables, or evaluation—this is a structural
//     parser only, intended for simple nginx-style configs used by the project.
//   - Header/casing semantics and nginx-specific validations are out of scope.
// -----------------------------------------------------------------------------

#include "config_parser.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <stack>
#include <string>
#include <vector>
std::string NginxConfig::ToString(int depth) {
  std::string serialized_config;
  for (const auto &statement : statements_) {
    serialized_config.append(statement->ToString(depth));
  }
  return serialized_config;
}
std::string NginxConfigStatement::ToString(int depth) {
  std::string serialized_statement;
  for (int i = 0; i < depth; ++i) {
    serialized_statement.append("  ");
  }
  for (unsigned int i = 0; i < tokens_.size(); ++i) {
    if (i != 0) {
      serialized_statement.append(" ");
    }
    serialized_statement.append(tokens_[i]);
  }
  if (child_block_.get() != nullptr) {
    serialized_statement.append(" {");
    serialized_statement.append(child_block_->ToString(depth + 1));
    for (int i = 0; i < depth; ++i) {
      serialized_statement.append("  ");
    }
    serialized_statement.append("}");
  } else {
    serialized_statement.append(";");
  }
  serialized_statement.append("\n");
  return serialized_statement;
}
const char *NginxConfigParser::TokenTypeAsString(TokenType type) {
  switch (type) {
  case TOKEN_TYPE_START:
    return "TOKEN_TYPE_START";
  case TOKEN_TYPE_NORMAL:
    return "TOKEN_TYPE_NORMAL";
  case TOKEN_TYPE_QUOTED_STRING:
    return "TOKEN_TYPE_QUOTED_STRING";
  case TOKEN_TYPE_START_BLOCK:
    return "TOKEN_TYPE_START_BLOCK";
  case TOKEN_TYPE_END_BLOCK:
    return "TOKEN_TYPE_END_BLOCK";
  case TOKEN_TYPE_COMMENT:
    return "TOKEN_TYPE_COMMENT";
  case TOKEN_TYPE_STATEMENT_END:
    return "TOKEN_TYPE_STATEMENT_END";
  case TOKEN_TYPE_EOF:
    return "TOKEN_TYPE_EOF";
  case TOKEN_TYPE_ERROR:
    return "TOKEN_TYPE_ERROR";
  default:
    return "Unknown token type";
  }
}
NginxConfigParser::TokenType NginxConfigParser::ParseToken(std::istream *input,
                                                           std::string *value) {
  TokenParserState state = TOKEN_STATE_INITIAL_WHITESPACE;
  char quote;
  bool escape = false, final = false;
  while (input->good()) {
    const char c = input->get();
    if (!input->good()) {
      break;
    }
    switch (state) {
    case TOKEN_STATE_INITIAL_WHITESPACE:
      switch (c) {
      case '{':
        *value = c;
        return TOKEN_TYPE_START_BLOCK;
      case '}':
        *value = c;
        return TOKEN_TYPE_END_BLOCK;
      case '#':
        *value = c;
        state = TOKEN_STATE_TOKEN_TYPE_COMMENT;
        continue;
      case '"':
        *value = c;
        quote = c;
        state = TOKEN_STATE_DOUBLE_QUOTE;
        continue;
      case '\'':
        *value = c;
        quote = c;
        state = TOKEN_STATE_SINGLE_QUOTE;
        continue;
      case ';':
        *value = c;
        return TOKEN_TYPE_STATEMENT_END;
      case ' ':
      case '\t':
      case '\n':
      case '\r':
        continue;
      default:
        *value += c;
        state = TOKEN_STATE_TOKEN_TYPE_NORMAL;
        continue;
      }
    case TOKEN_STATE_SINGLE_QUOTE:
    case TOKEN_STATE_DOUBLE_QUOTE:
      /*
       * Quoted token should be followed by whitespace (for some reason)
       * example_config, test02 alterred to pass...to have whitespace
       * in addition, it has a special TOKEN type
       * Finally, we allow for backslash escaping. For what?
       * the type of quote itself, backslash, and the usual suspects:
       * \n\t\r
       */
      if (c == '\\' && !escape) {
        escape = true;
      } else if (escape) {
        switch (c) {
        case 'n':
          *value += '\n';
          break;
        case 't':
          *value += '\t';
          break;
        case 'r':
          *value += '\r';
          break;
        default:
          /* escaped form is same as regular form */
          *value += c;
        }
        escape = false;
      } else if (c == quote) {
        *value += c;
        final = true;
      } else if (final) {
        final = false;
        if (c == ' ' || c == '\t' || c == '\n' || c == '\t')
          return TOKEN_TYPE_QUOTED_STRING;
        break;
      } else {
        *value += c;
      }
      continue;
    case TOKEN_STATE_TOKEN_TYPE_COMMENT:
      if (c == '\n' || c == '\r') {
        return TOKEN_TYPE_COMMENT;
      }
      *value += c;
      continue;
    case TOKEN_STATE_TOKEN_TYPE_NORMAL:
      if (c == ' ' || c == '\t' || c == '\n' || c == '\t' || c == ';' ||
          c == '{' || c == '}') {
        input->unget();
        return TOKEN_TYPE_NORMAL;
      }
      *value += c;
      continue;
    }
  }
  // If we get here, we reached the end of the file.
  if (state == TOKEN_STATE_SINGLE_QUOTE || state == TOKEN_STATE_DOUBLE_QUOTE) {
    return TOKEN_TYPE_ERROR;
  }
  return TOKEN_TYPE_EOF;
}
/* it is impossible to call Parse(...) with a nullptr in the first parameter
 * for example Parse(nullptr, any_other_argument_here_including_nullptr)
 * due to the call being ambiguous to the compiler (it can't tell which Parse
 * to call) */
bool NginxConfigParser::Parse(std::istream *config_file, NginxConfig *config) {
  if (config == nullptr)
    return false;
  std::stack<NginxConfig *> config_stack;
  config_stack.push(config);
  TokenType last_token_type = TOKEN_TYPE_START;
  TokenType token_type;
  while (true) {
    std::string token;
    token_type = ParseToken(config_file, &token);
    if (token_type == TOKEN_TYPE_ERROR) {
      break;
    }
    if (token_type == TOKEN_TYPE_COMMENT) {
      // Skip comments.
      continue;
    }
    if (token_type == TOKEN_TYPE_START) {
      // Error.
      break;
    } else if (token_type == TOKEN_TYPE_NORMAL ||
               token_type == TOKEN_TYPE_QUOTED_STRING) {
      if (last_token_type == TOKEN_TYPE_START ||
          last_token_type == TOKEN_TYPE_STATEMENT_END ||
          last_token_type == TOKEN_TYPE_START_BLOCK ||
          last_token_type == TOKEN_TYPE_END_BLOCK ||
          last_token_type == TOKEN_TYPE_NORMAL ||
          last_token_type == TOKEN_TYPE_QUOTED_STRING) {
        if (last_token_type != TOKEN_TYPE_NORMAL &&
            last_token_type != TOKEN_TYPE_QUOTED_STRING) {
          config_stack.top()->statements_.emplace_back(
              new NginxConfigStatement);
        }
        config_stack.top()->statements_.back().get()->tokens_.push_back(token);
      } else {
        // Error.
        break;
      }
    } else if (token_type == TOKEN_TYPE_STATEMENT_END) {
      if (last_token_type != TOKEN_TYPE_NORMAL &&
          last_token_type != TOKEN_TYPE_QUOTED_STRING) {
        // Error.
        break;
      }
    } else if (token_type == TOKEN_TYPE_START_BLOCK) {
      if (last_token_type != TOKEN_TYPE_NORMAL &&
          last_token_type != TOKEN_TYPE_QUOTED_STRING) {
        // Error.
        break;
      }
      NginxConfig *const new_config = new NginxConfig;
      config_stack.top()->statements_.back().get()->child_block_.reset(
          new_config);
      config_stack.push(new_config);
    } else if (token_type == TOKEN_TYPE_END_BLOCK) {
      if (last_token_type != TOKEN_TYPE_STATEMENT_END &&
              last_token_type != TOKEN_TYPE_END_BLOCK &&
              last_token_type != TOKEN_TYPE_START_BLOCK ||
          config_stack.size() <= 1) {
        // Error.
        break;
      }
      config_stack.pop();
    } else if (token_type == TOKEN_TYPE_EOF) {
      if (last_token_type != TOKEN_TYPE_STATEMENT_END &&
          last_token_type != TOKEN_TYPE_END_BLOCK &&
          last_token_type != TOKEN_TYPE_START) {
        // Error.
        break;
      }
      return config_stack.size() == 1;
    } else {
      // Error. Unknown token.
      break;
    }
    last_token_type = token_type;
  }
  std::cerr << "Bad transition from " << TokenTypeAsString(last_token_type)
            << " to " << TokenTypeAsString(token_type) << std::endl;
  return false;
}
bool NginxConfigParser::Parse(const char *file_name, NginxConfig *config) {
  std::ifstream config_file;
  config_file.open(file_name);
  if (!config_file.good()) {
    std::cerr << "Failed to open config file: " << file_name << std::endl;
    return false;
  }

  const bool return_value =
      Parse(dynamic_cast<std::istream *>(&config_file), config);
  config_file.close();
  return return_value;
}
