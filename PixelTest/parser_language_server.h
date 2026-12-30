#include "parser.h"
#include "parser_second_layer.h" // parser_language_server.c needs it

/// @brief Walk the "AST" until you reach 'positionIndex', and then 'return EnvVarList_Get(&_environmentVariables, identifierHash);'.
SyntaxNode* DeserializeContent_Definition(int positionIndex, int identifierHash);

/// @brief Internally is implemented as a 'while' loop.
void RecursiveSearch();

int parser_calc_DJB2_arbitrary_span(uint8_t* source, uint32_t start, uint32_t end);
