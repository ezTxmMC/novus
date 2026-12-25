package dev.novuslang.intellij.syntax

import com.intellij.psi.TokenType
import com.intellij.psi.tree.IElementType
import com.intellij.psi.tree.TokenSet
import dev.novuslang.intellij.lang.NovusLanguage

class NovusTokenType(debugName: String) : IElementType(debugName, NovusLanguage)

object NovusTokenTypes {
    val WHITE_SPACE: IElementType = TokenType.WHITE_SPACE
    val BAD_CHARACTER: IElementType = TokenType.BAD_CHARACTER

    val LINE_COMMENT = NovusTokenType("LINE_COMMENT")
    val BLOCK_COMMENT = NovusTokenType("BLOCK_COMMENT")
    val DOC_COMMENT = NovusTokenType("DOC_COMMENT")
    val SHEBANG = NovusTokenType("SHEBANG")

    val KEYWORD = NovusTokenType("KEYWORD")
    val PRIMITIVE_TYPE = NovusTokenType("PRIMITIVE_TYPE")
    val MANIFEST_DIRECTIVE = NovusTokenType("MANIFEST_DIRECTIVE")
    val ANNOTATION = NovusTokenType("ANNOTATION")
    val BOOLEAN = NovusTokenType("BOOLEAN")
    val NULL_LITERAL = NovusTokenType("NULL_LITERAL")

    val IDENTIFIER = NovusTokenType("IDENTIFIER")
    val TYPE_NAME = NovusTokenType("TYPE_NAME")
    val NUMBER = NovusTokenType("NUMBER")
    val STRING = NovusTokenType("STRING")
    val CHAR = NovusTokenType("CHAR")

    val OPERATOR = NovusTokenType("OPERATOR")
    val LBRACE = NovusTokenType("LBRACE")
    val RBRACE = NovusTokenType("RBRACE")
    val LPAREN = NovusTokenType("LPAREN")
    val RPAREN = NovusTokenType("RPAREN")
    val LBRACKET = NovusTokenType("LBRACKET")
    val RBRACKET = NovusTokenType("RBRACKET")
    val PUNCTUATION = NovusTokenType("PUNCTUATION")

    val TAG_NAME = NovusTokenType("TAG_NAME")
    val COMPONENT_TAG = NovusTokenType("COMPONENT_TAG")
    val ATTRIBUTE_NAME = NovusTokenType("ATTRIBUTE_NAME")
    val DIRECTIVE = NovusTokenType("DIRECTIVE")
    val TEMPLATE_MARKER = NovusTokenType("TEMPLATE_MARKER")
    val MARKDOWN_HEADING = NovusTokenType("MARKDOWN_HEADING")
    val MARKDOWN_CODE = NovusTokenType("MARKDOWN_CODE")
    val FRONTMATTER_KEY = NovusTokenType("FRONTMATTER_KEY")
    val TEMPLATE_TEXT = NovusTokenType("TEMPLATE_TEXT")

    val COMMENTS: TokenSet = TokenSet.create(LINE_COMMENT, BLOCK_COMMENT, DOC_COMMENT, SHEBANG)
    val STRINGS: TokenSet = TokenSet.create(STRING, CHAR)

    val KEYWORDS: Set<String> = setOf(
        "package", "import", "as", "extern", "define", "class", "abstract", "enum",
        "interface", "annotation", "based", "construct", "method", "async", "await",
        "thread", "virtual", "sync", "var", "final", "private", "public", "protected",
        "static", "native", "variadic", "get", "set", "prop", "ref", "if", "else",
        "while", "for", "in", "return", "break", "continue", "try", "catch", "throw",
        "defer", "println", "print", "eprintln", "this", "c", "cpp", "link", "libpath",
        "flag", "pkgconfig", "namespace"
    )

    val PRIMITIVE_TYPES: Set<String> = setOf(
        "string", "str", "integer", "int", "float", "double", "doub", "bool", "boolean",
        "array", "map", "object", "void", "ptr", "float32", "float64", "int8", "int16",
        "int32", "int64", "uint8", "uint16", "uint32", "uint64", "byte", "char", "usize"
    )

    val MANIFEST_DIRECTIVES: Set<String> = setOf(
        "project", "version", "main", "lib", "output", "novus", "mode", "title", "width",
        "height", "icon", "identifier", "author", "description", "cc", "link", "include",
        "libpath", "cflag", "ldflag", "pkgconfig", "require", "replace", "module", "parent",
        "extension", "nvhext", "nvhdirective", "nvhimport", "nvhhead", "nvhstyle", "nvhscript"
    )
}
