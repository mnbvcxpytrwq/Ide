#include "parser_language_server.h"

/// @brief Walk the "AST" until you reach 'positionIndex', and then 'return EnvVarList_Get(&_environmentVariables, identifierHash);'.
SyntaxNode* DeserializeContent_Definition(int positionIndex, int identifierHash) {
    RecursiveSearch_Args_reset(positionIndex);

    RecursiveSearch();
    SyntaxNode* result_node = variable_RecursiveSearch_Args.TargetNode;

    Stack_ValueTuple_SyntaxNode_int_bool_clear(&variable_RecursiveSearch_Args.ReturnStack);
    Stack_SyntaxNode_clear(&variable_RecursiveSearch_Args.InclusiveFinalNodeToConsiderAtEachDepth);

    if (result_node != NULL && result_node->syntaxKind == SyntaxKind_VariableReferenceNode)
    {
        SyntaxNode* referenceNode = result_node;
        if (referenceNode->declarationNode->syntaxKind == SyntaxKind_VariableDeclarationNode)
        {
            SyntaxNode* declarationNode = referenceNode->declarationNode;
            if (declarationNode->parent != NULL)
            {
                int indexOf = SyntaxNodeList_IndexOf(&declarationNode->parent->children, declarationNode);
                if (indexOf != -1)
                {
                    SyntaxNode* targetScopeProvider = declarationNode->parent;

                    bool isFirstLoop = true;

                    while (targetScopeProvider != NULL)
                    {
                        if (isFirstLoop)
                        {
                            isFirstLoop = false;
                            Stack_SyntaxNode_push(&variable_RecursiveSearch_Args.InclusiveFinalNodeToConsiderAtEachDepth, declarationNode);
                            if (targetScopeProvider != &_globalNode)
                            {
                                Stack_SyntaxNode_push(&variable_RecursiveSearch_Args.InclusiveFinalNodeToConsiderAtEachDepth, targetScopeProvider);
                            }
                        }
                        else
                        {
                            if (targetScopeProvider != &_globalNode)
                            {
                                Stack_SyntaxNode_push(&variable_RecursiveSearch_Args.InclusiveFinalNodeToConsiderAtEachDepth, targetScopeProvider);
                            }
                        }
                        targetScopeProvider = targetScopeProvider->parent;
                    }

                    targetScopeProvider = &_globalNode;
                    SyntaxNode* finalNodeToConsider = Stack_SyntaxNode_pop(&variable_RecursiveSearch_Args.InclusiveFinalNodeToConsiderAtEachDepth);

                    variable_RecursiveSearch_Args.CurrentIndexPosition = 0;

                    // TODO: This should probably start as false (it was required to start as false in a similar but not exactly the same scenario)
                    bool isNaturalHandOff = true;

                    SyntaxNodeList* scope = &targetScopeProvider->children;
                    // args.CurrentIndexPosition += scope.DistanceFromPreviousNode_TheOnePriorToTheScope; // 0 for global node

                    int i = 0;
                    while (targetScopeProvider != NULL)
                    {
                        for (; i < scope->count; i++)
                        {
                            SyntaxNode* childNode = scope->items[i];
                            variable_RecursiveSearch_Args.CurrentIndexPosition += childNode->position/*DistanceFromPreviousNode*/;
                            if (childNode->children.items != NULL)
                            {
                                if (childNode != finalNodeToConsider)
                                {
                                    Stack_ValueTuple_SyntaxNode_int_bool_push(&variable_RecursiveSearch_Args.ReturnStack, (ValueTuple_SyntaxNode_int_bool){.ScopeProvider=targetScopeProvider, .ChildIndexOfScopeProviderAmongItsSiblings=i, .IsAtAnAfter=false});
                                }
                                else
                                {
                                    finalNodeToConsider = Stack_SyntaxNode_pop(&variable_RecursiveSearch_Args.InclusiveFinalNodeToConsiderAtEachDepth);
                                }
                                targetScopeProvider = childNode;
                                scope = &targetScopeProvider->children;
                                //variable_RecursiveSearch_Args.CurrentIndexPosition += scope.DistanceFromPreviousNode_TheOnePriorToTheScope;
                                isNaturalHandOff = true;
                                break;
                            }
                            else
                            {
                                if (childNode == finalNodeToConsider)
                                {
                                    Stack_ValueTuple_SyntaxNode_int_bool_clear(&variable_RecursiveSearch_Args.ReturnStack); // TODO: Don't do this just anxiety I have no reason for this line to exist?
                                    targetScopeProvider = NULL;
                                    break;
                                }
                            }
                        }
                        if (isNaturalHandOff)
                        {
                            isNaturalHandOff = false;
                            i = 0;
                        }
                        else
                        {
                            if (variable_RecursiveSearch_Args.ReturnStack.count > 0)
                            {
                                //variable_RecursiveSearch_Args.CurrentIndexPosition += scope.DistanceFromPreviousNode_TheLastOnePriorToScopeEnding;
                                ValueTuple_SyntaxNode_int_bool returnEntry = Stack_ValueTuple_SyntaxNode_int_bool_pop(&variable_RecursiveSearch_Args.ReturnStack);
                                targetScopeProvider = returnEntry.ScopeProvider;
                                scope = &targetScopeProvider->children;
                                i = returnEntry.ChildIndexOfScopeProviderAmongItsSiblings + 1;
                            }
                            else
                            {
                                targetScopeProvider = NULL;
                            }
                        }
                    }

                    Stack_ValueTuple_SyntaxNode_int_bool_clear(&variable_RecursiveSearch_Args.ReturnStack);
                    Stack_SyntaxNode_clear(&variable_RecursiveSearch_Args.InclusiveFinalNodeToConsiderAtEachDepth);

                    return variable_RecursiveSearch_Args.TargetNode;
                }
            }
        }
    }

    return NULL;
}

/// @brief Internally is implemented as a 'while' loop.
void RecursiveSearch() {
    SyntaxNodeList* scope = &variable_RecursiveSearch_Args.ScopeProvider->children;
    int i = 0;

    while (true)
    {
        bool descended = false;

        for (; i < scope->count; i++)
        {
            SyntaxNode* child_node = scope->items[i];
            //args.CurrentIndexPosition += child_node->DistanceFromPreviousNode;

            if (variable_RecursiveSearch_Args.TargetIndexPosition >= variable_RecursiveSearch_Args.CurrentIndexPosition && variable_RecursiveSearch_Args.TargetIndexPosition <= variable_RecursiveSearch_Args.CurrentIndexPosition /*+ child_node->Length*/)
            {
                variable_RecursiveSearch_Args.TargetNode = child_node;
                return;
            }
            else if (variable_RecursiveSearch_Args.TargetIndexPosition < variable_RecursiveSearch_Args.CurrentIndexPosition)
            {
                return;
            }
            else if (variable_RecursiveSearch_Args.TargetIndexPosition > variable_RecursiveSearch_Args.CurrentIndexPosition)
            {
                if (child_node->children.items != NULL)
                {
                    Stack_ValueTuple_SyntaxNode_int_bool_push(&variable_RecursiveSearch_Args.ReturnStack, (ValueTuple_SyntaxNode_int_bool){.ScopeProvider=variable_RecursiveSearch_Args.ScopeProvider, .ChildIndexOfScopeProviderAmongItsSiblings=i+1, .IsAtAnAfter=false});
                    variable_RecursiveSearch_Args.ScopeProvider = child_node;
                    scope = &variable_RecursiveSearch_Args.ScopeProvider->children;
                    //args.CurrentIndexPosition += scope.DistanceFromPreviousNode_TheOnePriorToTheScope;
                    i = 0;
                    descended = true;
                    break;
                }
            }
        }

        if (!descended)
        {
            if (variable_RecursiveSearch_Args.ReturnStack.count > 0)
            {
                //variable_RecursiveSearch_Args.CurrentIndexPosition += scope.DistanceFromPreviousNode_TheLastOnePriorToScopeEnding;
                ValueTuple_SyntaxNode_int_bool parentContext = Stack_ValueTuple_SyntaxNode_int_bool_pop(&variable_RecursiveSearch_Args.ReturnStack);
                variable_RecursiveSearch_Args.ScopeProvider = parentContext.ScopeProvider;
                scope = &variable_RecursiveSearch_Args.ScopeProvider->children;
                i = parentContext.ChildIndexOfScopeProviderAmongItsSiblings;
            }
            else
            {
                return;
            }
        }
    }
}

int parser_calc_DJB2_arbitrary_span(uint8_t* source, uint32_t start, uint32_t end) {
    size_t pos = start;
    //size_t tokenStartPos = pos;
    uint32_t hash = 5381; // DJB2 hash

    while (pos < end) {
        uint8_t b = source[pos];
        if (isIdentifierChar[b] != 0) {
            hash = ((hash << 5) + hash) + b;
            pos++;
        }
        else {
            break;
        }
    }

    return hash;
}
