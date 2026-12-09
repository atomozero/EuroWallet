/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, EuroWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef MARKDOWN_TEXT_H
#define MARKDOWN_TEXT_H


#include <stddef.h>

#include <string>
#include <vector>


// Exchanges publish their terms of service in Markdown, often even when
// plain text is asked for. These functions turn it into text to read in
// a text view: hard-wrapped paragraphs are joined, list items get a
// bullet, emphasis and link markup is removed, and headings are listed so
// that the view can set them in bold.


struct TextHeading {
			size_t				offset;
				// in bytes, in the converted text
			size_t				length;
			int					level;
				// 1 for "#", 2 for "##", ...
};


// Whether the text uses Markdown headings, the sign that it is not meant
// to be read as it is.
bool LooksLikeMarkdown(const std::string& text);

std::string MarkdownToText(const std::string& markdown,
	std::vector<TextHeading>& headings);


#endif	// MARKDOWN_TEXT_H
