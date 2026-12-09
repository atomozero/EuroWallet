/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "MarkdownText.h"

#include <ctype.h>


static const char* kBullet = "\xE2\x80\xA2";
	// U+2022 BULLET
static const char* kNestedIndent = "    ";


enum block_type {
	kParagraphBlock,
	kHeadingBlock,
	kItemBlock
};


struct Block {
			block_type			type;
			std::string			text;
			std::string			marker;
				// of a list item: the bullet or "1."
			int					level;
				// of a heading
			bool				nested;
				// a list item inside another one
};


static std::string
Trim(const std::string& text)
{
	size_t start = text.find_first_not_of(" \t");
	if (start == std::string::npos)
		return "";
	size_t end = text.find_last_not_of(" \t");
	return text.substr(start, end - start + 1);
}


static size_t
LeadingSpaces(const std::string& line)
{
	size_t count = 0;
	while (count < line.size() && (line[count] == ' ' || line[count] == '\t'))
		count++;
	return count;
}


static bool
AllOf(const std::string& text, char character)
{
	if (text.empty())
		return false;
	for (size_t i = 0; i < text.size(); i++) {
		if (text[i] != character)
			return false;
	}
	return true;
}


// "# Title", "## Title ##": the level, or 0 for a line that is no heading
static int
HeadingLevel(const std::string& trimmed, std::string& text)
{
	size_t level = 0;
	while (level < trimmed.size() && trimmed[level] == '#')
		level++;
	if (level == 0 || level > 6
		|| (level < trimmed.size() && trimmed[level] != ' ')) {
		return 0;
	}

	text = Trim(trimmed.substr(level));
	size_t end = text.find_last_not_of('#');
	text = end == std::string::npos ? "" : Trim(text.substr(0, end + 1));
	return static_cast<int>(level);
}


// "---", "* * *", "___"
static bool
IsRule(const std::string& trimmed)
{
	std::string compact;
	for (size_t i = 0; i < trimmed.size(); i++) {
		if (trimmed[i] != ' ')
			compact += trimmed[i];
	}
	return compact.size() >= 3
		&& (AllOf(compact, '-') || AllOf(compact, '*') || AllOf(compact, '_'));
}


static bool
ListItem(const std::string& trimmed, std::string& marker, std::string& text)
{
	if (trimmed.size() >= 2
		&& (trimmed[0] == '-' || trimmed[0] == '*' || trimmed[0] == '+')
		&& (trimmed[1] == ' ' || trimmed[1] == '\t')) {
		marker = kBullet;
		text = Trim(trimmed.substr(2));
		return true;
	}

	size_t digits = 0;
	while (digits < trimmed.size() && isdigit((unsigned char)trimmed[digits]))
		digits++;
	if (digits > 0 && digits < 10 && digits + 1 < trimmed.size()
		&& (trimmed[digits] == '.' || trimmed[digits] == ')')
		&& trimmed[digits + 1] == ' ') {
		marker = trimmed.substr(0, digits) + ".";
		text = Trim(trimmed.substr(digits + 2));
		return true;
	}
	return false;
}


// Removes the markup inside a paragraph: strong emphasis, code spans,
// escapes, autolinks and links, which keep their address in brackets.
static std::string
InlineText(const std::string& text)
{
	std::string result;
	size_t i = 0;
	while (i < text.size()) {
		char character = text[i];

		if ((character == '*' || character == '_') && i + 1 < text.size()
			&& text[i + 1] == character) {
			i += 2;
			continue;
		}
		if (character == '`') {
			i++;
			continue;
		}
		if (character == '\\' && i + 1 < text.size()
			&& ispunct((unsigned char)text[i + 1])) {
			result += text[i + 1];
			i += 2;
			continue;
		}
		if (character == '<') {
			size_t end = text.find('>', i);
			if (end != std::string::npos) {
				std::string inner = text.substr(i + 1, end - i - 1);
				if (inner.find(' ') == std::string::npos
					&& (inner.find('@') != std::string::npos
						|| inner.compare(0, 4, "http") == 0)) {
					if (inner.compare(0, 7, "mailto:") == 0)
						inner.erase(0, 7);
					result += inner;
					i = end + 1;
					continue;
				}
			}
		}
		if (character == '[') {
			size_t close = text.find(']', i);
			if (close != std::string::npos && close + 1 < text.size()
				&& text[close + 1] == '(') {
				size_t end = text.find(')', close);
				if (end != std::string::npos) {
					std::string label = InlineText(
						text.substr(i + 1, close - i - 1));
					std::string address = text.substr(close + 2,
						end - close - 2);
					result += label;
					if (address != label && !address.empty())
						result += " (" + address + ")";
					i = end + 1;
					continue;
				}
			}
		}

		result += character;
		i++;
	}
	return result;
}


bool
LooksLikeMarkdown(const std::string& text)
{
	size_t start = 0;
	while (start < text.size()) {
		size_t end = text.find('\n', start);
		if (end == std::string::npos)
			end = text.size();
		std::string heading;
		if (HeadingLevel(text.substr(start, end - start), heading) > 0)
			return true;
		start = end + 1;
	}
	return false;
}


std::string
MarkdownToText(const std::string& markdown,
	std::vector<TextHeading>& headings)
{
	std::vector<Block> blocks;
	bool open = false;
		// whether the next line continues the last block

	size_t start = 0;
	while (start <= markdown.size()) {
		size_t end = markdown.find('\n', start);
		if (end == std::string::npos)
			end = markdown.size();
		std::string line = markdown.substr(start, end - start);
		start = end + 1;
		if (!line.empty() && line[line.size() - 1] == '\r')
			line.erase(line.size() - 1);

		std::string trimmed = Trim(line);
		if (trimmed.empty()) {
			open = false;
			continue;
		}

		std::string text;
		std::string marker;
		int level = HeadingLevel(trimmed, text);
		Block* last = blocks.empty() ? NULL : &blocks.back();

		if (level > 0) {
			Block block = { kHeadingBlock, text, "", level, false };
			blocks.push_back(block);
			open = false;
		} else if (open && last->type == kParagraphBlock
			&& (AllOf(trimmed, '=') || AllOf(trimmed, '-'))) {
			// a heading underlined with "===" or "---"
			last->type = kHeadingBlock;
			last->level = trimmed[0] == '=' ? 1 : 2;
			open = false;
		} else if (IsRule(trimmed)) {
			open = false;
		} else if (ListItem(trimmed, marker, text)) {
			Block block = { kItemBlock, text, marker, 0,
				LeadingSpaces(line) >= 2 };
			blocks.push_back(block);
			open = true;
		} else if (open) {
			last->text += " " + trimmed;
		} else {
			Block block = { kParagraphBlock, trimmed, "", 0, false };
			blocks.push_back(block);
			open = true;
		}
	}

	std::string result;
	for (size_t i = 0; i < blocks.size(); i++) {
		const Block& block = blocks[i];
		if (i > 0) {
			result += block.type == kItemBlock
				&& blocks[i - 1].type == kItemBlock ? "\n" : "\n\n";
		}

		std::string text = InlineText(block.text);
		if (block.type == kHeadingBlock) {
			TextHeading heading = { result.size(), text.size(), block.level };
			headings.push_back(heading);
		} else if (block.type == kItemBlock) {
			if (block.nested)
				result += kNestedIndent;
			result += block.marker + " ";
		}
		result += text;
	}
	return result;
}
