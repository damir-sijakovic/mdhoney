#include "markdown.h"

#include "md4c-html.h"

#include <cctype>
#include <map>

namespace
{
void append_output(const MD_CHAR* text, MD_SIZE size, void* user)
{
    static_cast<std::string*>(user)->append(text, size);
}

void replace_all(std::string& s, const std::string& from, const std::string& to)
{
    for(size_t pos = s.find(from); pos != std::string::npos; pos = s.find(from, pos + to.size()))
    {
        s.replace(pos, from.size(), to);
    }
}

std::string unescape(std::string s)
{
    replace_all(s, "&lt;", "<");
    replace_all(s, "&gt;", ">");
    replace_all(s, "&quot;", "\"");
    replace_all(s, "&#39;", "'");
    replace_all(s, "&amp;", "&");
    return s;
}

// Plain text of an HTML fragment: tags removed, the entities md4c emits decoded.
std::string html_text(const std::string& html)
{
    std::string out;
    bool        in_tag = false;
    for(char c : html)
    {
        if(c == '<')
        {
            in_tag = true;
        } else if(c == '>')
        {
            in_tag = false;
        } else if(!in_tag)
        {
            out += c;
        }
    }
    return unescape(out);
}

std::string escape(std::string s)
{
    replace_all(s, "&", "&amp;");
    replace_all(s, "<", "&lt;");
    replace_all(s, ">", "&gt;");
    replace_all(s, "\"", "&quot;");
    return s;
}

struct tag_t
{
    std::string                        name; // lower case, "/a" for a closing tag
    std::map<std::string, std::string> attrs;
    size_t                             end = 0; // just after the '>'
};

// Reads the tag that starts with the '<' at pos. Returns false if it isn't one.
bool read_tag(const std::string& html, size_t pos, tag_t& tag)
{
    auto space = [&](size_t i) { return std::isspace(static_cast<unsigned char>(html[i])) != 0; };
    auto lower = [](std::string s) {
        for(char& c : s)
        {
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        return s;
    };
    size_t i = pos + 1, start = i;
    while(i < html.size() && (std::isalnum(static_cast<unsigned char>(html[i])) || (html[i] == '/' && i == start)))
    {
        i++;
    }
    tag.name = lower(html.substr(start, i - start));
    tag.attrs.clear();
    while(i < html.size() && html[i] != '>')
    {
        if(space(i) || html[i] == '/')
        {
            i++;
            continue;
        }
        start = i++; // an attribute name has at least one character, whatever it is
        while(i < html.size() && !space(i) && html[i] != '=' && html[i] != '>' && html[i] != '/')
        {
            i++;
        }
        std::string name = lower(html.substr(start, i - start)), value;
        while(i < html.size() && space(i))
        {
            i++;
        }
        if(i < html.size() && html[i] == '=')
        {
            i++;
            while(i < html.size() && space(i))
            {
                i++;
            }
            if(i < html.size() && (html[i] == '"' || html[i] == '\''))
            {
                size_t close = html.find(html[i], i + 1);
                if(close == std::string::npos)
                {
                    return false;
                }
                value = html.substr(i + 1, close - i - 1);
                i     = close + 1;
            } else
            {
                start = i;
                while(i < html.size() && !space(i) && html[i] != '>')
                {
                    i++;
                }
                value = html.substr(start, i - start);
            }
        }
        tag.attrs.emplace(name, unescape(value));
    }
    tag.end = i + 1;
    return !tag.name.empty() && i < html.size();
}

// Adds id="slug" to <h1>..<h6>, de-duplicating like GitHub (intro, intro-1, ...).
std::string add_heading_ids(const std::string& html, std::string& title)
{
    std::string                out;
    std::map<std::string, int> used;
    size_t                     pos = 0;
    out.reserve(html.size() + html.size() / 16);

    while(true)
    {
        size_t h = html.find("<h", pos);
        if(h == std::string::npos || h + 3 >= html.size())
        {
            break;
        }
        char level = html[h + 2];
        if(level < '1' || level > '6' || html[h + 3] != '>')
        {
            out.append(html, pos, h + 2 - pos);
            pos = h + 2;
            continue;
        }
        std::string close = std::string("</h") + level + ">";
        size_t      end   = html.find(close, h);
        if(end == std::string::npos)
        {
            break;
        }
        std::string text = html_text(html.substr(h + 4, end - (h + 4)));
        if(title.empty() && level == '1')
        {
            title = text;
        }
        std::string slug  = slugify(text);
        int         count = used[slug]++;
        if(count > 0)
        {
            slug += "-" + std::to_string(count);
        }
        out.append(html, pos, h - pos);
        out += std::string("<h") + level + " id=\"" + slug + "\">";
        pos = h + 4;
    }
    out.append(html, pos, std::string::npos);
    return out;
}
} // namespace

std::string slugify(const std::string& text)
{
    std::string slug;
    for(unsigned char c : text)
    {
        if(c >= 0x80 || std::isalnum(c) || c == '-' || c == '_')
        {
            slug += static_cast<char>(c < 0x80 ? std::tolower(c) : c);
        } else if(c == ' ')
        {
            slug += '-';
        }
    }
    return slug;
}

std::string arrange_images(const std::string& html, const std::function<image_view(const std::string&)>& view_of)
{
    std::string out;
    size_t      done    = 0; // copied up to here
    bool        in_link = false;
    for(size_t pos = html.find('<'); pos != std::string::npos; pos = html.find('<', pos))
    {
        if(html.compare(pos, 4, "<!--") == 0)
        {
            pos = html.find("-->", pos);
            continue;
        }
        tag_t tag;
        if(!read_tag(html, pos, tag))
        {
            pos++;
            continue;
        }
        if(tag.name == "a" || tag.name == "/a")
        {
            in_link = tag.name == "a" && tag.attrs.count("href") != 0;
        } else if(image_view view = image_view::show;
                  tag.name == "img" && (view = view_of(tag.attrs["src"])) != image_view::show)
        {
            const std::string& src = tag.attrs["src"];
            std::string        alt = tag.attrs["alt"];
            if(alt.find_first_not_of(" \t\r\n") == std::string::npos)
            {
                std::string name = src.substr(0, src.find_first_of("?#"));
                name             = name.substr(name.find_last_of('/') + 1);
                alt              = name.empty() ? "image" : name;
            }
            std::string label = view == image_view::link ? html.substr(pos, tag.end - pos)
                                                         : "<span class=\"alt-image\">" + escape(alt) + "</span>";
            bool        web   = src.rfind("http://", 0) == 0 || src.rfind("https://", 0) == 0;
            if(web && !in_link)
            {
                label = "<a href=\"" + escape(src) + "\">" + label + "</a>";
            }
            out.append(html, done, pos - done);
            out += label;
            done = tag.end;
        }
        pos = tag.end;
    }
    out.append(html, done, std::string::npos);
    return out;
}

md_result markdown_to_html(const std::string& markdown)
{
    md_result   result;
    std::string html;
    if(md_html(markdown.data(), static_cast<MD_SIZE>(markdown.size()), append_output, &html, MD_DIALECT_GITHUB,
               MD_HTML_FLAG_SKIP_UTF8_BOM) != 0)
    {
        result.html = "<p>Failed to parse Markdown.</p>";
        return result;
    }

    // U+2611 BALLOT BOX WITH CHECK, U+2610 BALLOT BOX
    replace_all(html, "<input type=\"checkbox\" class=\"task-list-item-checkbox\" disabled checked>",
                "<span class=\"task-box done\">☑</span> ");
    replace_all(html, "<input type=\"checkbox\" class=\"task-list-item-checkbox\" disabled>",
                "<span class=\"task-box\">☐</span> ");

    result.html = add_heading_ids(html, result.title);
    return result;
}
