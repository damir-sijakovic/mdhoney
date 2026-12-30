// Markdown to HTML conversion (md4c, GitHub dialect) with reader-friendly post-processing.
#pragma once

#include <functional>
#include <string>

struct md_result
{
    std::string html;  // HTML fragment for <body>
    std::string title; // text of the first <h1>, empty if there is none
};

// Converts Markdown to HTML. Headings get GitHub-style ids (for #anchor links) and task list
// checkboxes are replaced with ballot box glyphs, since litehtml does not draw form controls.
md_result markdown_to_html(const std::string& markdown);

enum class image_view
{
    show,
    link, // show, with a link to the image
    alt   // show the alt text instead, with a link to the image if it is on the web
};

// Changes every <img> to the view that view_of(src) asks for. Images inside a link keep that link.
std::string arrange_images(const std::string& html, const std::function<image_view(const std::string&)>& view_of);

// GitHub-style heading anchor: "Hello, World!" -> "hello-world".
std::string slugify(const std::string& text);
