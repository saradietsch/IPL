/*
 * Educational Mini compiler.
 * Demonstrates the translation pipeline for documented Mini 1.0 programs.
 * Diagnostics and edge-case handling are intentionally limited.
 * See the project specification and documented limitations.
 */

#include "lower.hpp"

#include <memory>
#include <utility>
#include <vector>

namespace mini {
namespace {

Statement lowerStatement(Statement statement);

void lowerStatements(std::vector<Statement> &statements) {
  for (auto &statement : statements) {
    statement = lowerStatement(std::move(statement));
  }
}

Statement lowerStatement(Statement statement) {
  // WEEK08: lower the block's statements, keep the block itself.
  if (auto *block = std::get_if<BlockStatement>(&statement.node)) {
    lowerStatements(block->statements);
    return statement;
  }
  // done

  // WEEK08: lower both if branches (don't pick one, that happens at runtime).
  if (auto *branch = std::get_if<IfStatement>(&statement.node)) {
    *branch->then_branch = lowerStatement(std::move(*branch->then_branch));

    if (branch->else_branch){ // else is optional, check for null first
      *branch->else_branch = lowerStatement(std::move(*branch->else_branch));
    }
    return statement;
  }
  // done

  // WEEK08: rewrite for into { initializer; while (condition) { body; update; } }
  if (auto *loop = std::get_if<ForStatement>(&statement.node)) {
    const auto span = statement.span; // save span for the new nodes

    // move the pieces out of the for node
    Statement initializer = std::move(*loop->initializer);
    Statement update = std::move(*loop->update);
    Expression condition = std::move(loop->condition);
    Statement body = lowerStatement(std::move(*loop->body)); // lower nested loops in the body

    // while body: original body as one whole block, then the update
    std::vector<Statement> whilebody;
    whilebody.push_back(std::move(body)); // keep body as its own block so its scope stays separate
    whilebody.push_back(std::move(update));

    Statement whileblock{span, BlockStatement{std::move(whilebody)}};
    Statement whileloop{span, WhileStatement{std::move(condition),
                                             std::make_unique<Statement>(std::move(whileblock))}};

    // outer block: initializer then while, so the loop variable doesn't escape
    std::vector<Statement> outer;
    outer.push_back(std::move(initializer));
    outer.push_back(std::move(whileloop));

    return Statement{span, BlockStatement{std::move(outer)}};
  }
  // done

  // everything else passes through unchanged
  return statement;
}

} // namespace

Program lower(Program program) {
  lowerStatements(program.main_body);
  return program;
}

} // namespace mini
