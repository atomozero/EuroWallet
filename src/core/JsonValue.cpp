/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, EuroWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "JsonValue.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>


static const int32 kMaxNestingDepth = 256;

static const JsonValue sNullValue;
static const std::string sEmptyString;


JsonValue::JsonValue()
	:
	fType(kNull),
	fBool(false)
{
}


JsonValue
JsonValue::MakeBool(bool value)
{
	JsonValue result;
	result.fType = kBool;
	result.fBool = value;
	return result;
}


JsonValue
JsonValue::MakeNumber(const std::string& text)
{
	JsonValue result;
	result.fType = kNumber;
	result.fText = text;
	return result;
}


JsonValue
JsonValue::MakeNumber(int64 value)
{
	char buffer[32];
	snprintf(buffer, sizeof(buffer), "%lld", static_cast<long long>(value));
	return MakeNumber(std::string(buffer));
}


JsonValue
JsonValue::MakeString(const std::string& value)
{
	JsonValue result;
	result.fType = kString;
	result.fText = value;
	return result;
}


JsonValue
JsonValue::MakeArray()
{
	JsonValue result;
	result.fType = kArray;
	return result;
}


JsonValue
JsonValue::MakeObject()
{
	JsonValue result;
	result.fType = kObject;
	return result;
}


bool
JsonValue::AsBool(bool fallback) const
{
	if (fType != kBool)
		return fallback;
	return fBool;
}


int64
JsonValue::AsInt(int64 fallback) const
{
	if (fType != kNumber)
		return fallback;

	char* end = NULL;
	long long value = strtoll(fText.c_str(), &end, 10);
	if (end == NULL || *end != '\0')
		return fallback;
	return value;
}


const std::string&
JsonValue::AsString() const
{
	if (fType != kString)
		return sEmptyString;
	return fText;
}


const JsonValue&
JsonValue::Get(const std::string& key) const
{
	if (fType != kObject)
		return sNullValue;

	std::map<std::string, JsonValue>::const_iterator found = fObject.find(key);
	if (found == fObject.end())
		return sNullValue;
	return found->second;
}


bool
JsonValue::Has(const std::string& key) const
{
	return fType == kObject && fObject.count(key) > 0;
}


JsonValue&
JsonValue::Set(const std::string& key, const JsonValue& value)
{
	if (fType != kObject)
		*this = MakeObject();
	fObject[key] = value;
	return *this;
}


size_t
JsonValue::Size() const
{
	if (fType == kArray)
		return fArray.size();
	if (fType == kObject)
		return fObject.size();
	return 0;
}


const JsonValue&
JsonValue::At(size_t index) const
{
	if (fType != kArray || index >= fArray.size())
		return sNullValue;
	return fArray[index];
}


JsonValue&
JsonValue::Append(const JsonValue& value)
{
	if (fType != kArray)
		*this = MakeArray();
	fArray.push_back(value);
	return *this;
}


// #pragma mark - serialization


std::string
JsonEscape(const std::string& text)
{
	std::string output;
	output.reserve(text.size() + 2);
	output += '"';

	for (size_t i = 0; i < text.size(); i++) {
		unsigned char character = static_cast<unsigned char>(text[i]);
		switch (character) {
			case '"':
				output += "\\\"";
				break;
			case '\\':
				output += "\\\\";
				break;
			case '\n':
				output += "\\n";
				break;
			case '\r':
				output += "\\r";
				break;
			case '\t':
				output += "\\t";
				break;
			case '\b':
				output += "\\b";
				break;
			case '\f':
				output += "\\f";
				break;
			default:
			{
				if (character < 0x20) {
					char buffer[8];
					snprintf(buffer, sizeof(buffer), "\\u%04x", character);
					output += buffer;
				} else {
					// UTF-8 passes through unchanged
					output += static_cast<char>(character);
				}
				break;
			}
		}
	}

	output += '"';
	return output;
}


std::string
JsonValue::Serialize() const
{
	std::string output;
	_Serialize(output);
	return output;
}


void
JsonValue::_Serialize(std::string& output) const
{
	switch (fType) {
		case kNull:
			output += "null";
			break;
		case kBool:
			output += fBool ? "true" : "false";
			break;
		case kNumber:
			output += fText;
			break;
		case kString:
			output += JsonEscape(fText);
			break;
		case kArray:
		{
			output += '[';
			for (size_t i = 0; i < fArray.size(); i++) {
				if (i > 0)
					output += ',';
				fArray[i]._Serialize(output);
			}
			output += ']';
			break;
		}
		case kObject:
		{
			output += '{';
			bool first = true;
			std::map<std::string, JsonValue>::const_iterator iterator;
			for (iterator = fObject.begin(); iterator != fObject.end();
					iterator++) {
				if (!first)
					output += ',';
				first = false;
				output += JsonEscape(iterator->first);
				output += ':';
				iterator->second._Serialize(output);
			}
			output += '}';
			break;
		}
	}
}


// #pragma mark - parser


namespace {

class JsonParser {
public:
								JsonParser(const std::string& text);

			bool				ParseDocument(JsonValue& _value, std::string& _error);

private:
			void				_SkipWhitespace();
			bool				_Fail(std::string& _error, const char* what);
			bool				_ConsumeLiteral(const char* literal);
			bool				_ParseValue(JsonValue& _value, std::string& _error);
			bool				_ParseNumber(JsonValue& _value, std::string& _error);
			bool				_ParseString(std::string& _string, std::string& _error);
			bool				_ParseHex4(uint32& _codePoint);
			bool				_ParseArray(JsonValue& _value, std::string& _error);
			bool				_ParseObject(JsonValue& _value, std::string& _error);

	static	void				_AppendUtf8(std::string& output, uint32 codePoint);

private:
			const std::string&	fText;
			size_t				fPosition;
			int32				fDepth;
};


JsonParser::JsonParser(const std::string& text)
	:
	fText(text),
	fPosition(0),
	fDepth(0)
{
}


bool
JsonParser::ParseDocument(JsonValue& _value, std::string& _error)
{
	_SkipWhitespace();
	if (!_ParseValue(_value, _error))
		return false;

	_SkipWhitespace();
	if (fPosition != fText.size())
		return _Fail(_error, "trailing characters");
	return true;
}


void
JsonParser::_SkipWhitespace()
{
	while (fPosition < fText.size()) {
		char character = fText[fPosition];
		if (character != ' ' && character != '\t' && character != '\n'
			&& character != '\r') {
			break;
		}
		fPosition++;
	}
}


bool
JsonParser::_Fail(std::string& _error, const char* what)
{
	char buffer[128];
	snprintf(buffer, sizeof(buffer), "%s at offset %lu", what,
		static_cast<unsigned long>(fPosition));
	_error = buffer;
	return false;
}


bool
JsonParser::_ConsumeLiteral(const char* literal)
{
	size_t length = strlen(literal);
	if (fText.compare(fPosition, length, literal) != 0)
		return false;
	fPosition += length;
	return true;
}


bool
JsonParser::_ParseValue(JsonValue& _value, std::string& _error)
{
	if (fPosition >= fText.size())
		return _Fail(_error, "unexpected end");

	char character = fText[fPosition];
	if (character == '{')
		return _ParseObject(_value, _error);
	if (character == '[')
		return _ParseArray(_value, _error);
	if (character == '"') {
		std::string string;
		if (!_ParseString(string, _error))
			return false;
		_value = JsonValue::MakeString(string);
		return true;
	}
	if (_ConsumeLiteral("true")) {
		_value = JsonValue::MakeBool(true);
		return true;
	}
	if (_ConsumeLiteral("false")) {
		_value = JsonValue::MakeBool(false);
		return true;
	}
	if (_ConsumeLiteral("null")) {
		_value = JsonValue();
		return true;
	}
	if (character == '-' || (character >= '0' && character <= '9'))
		return _ParseNumber(_value, _error);

	return _Fail(_error, "unexpected character");
}


bool
JsonParser::_ParseNumber(JsonValue& _value, std::string& _error)
{
	size_t start = fPosition;
	if (fText[fPosition] == '-')
		fPosition++;

	bool haveDigit = false;
	while (fPosition < fText.size()) {
		char character = fText[fPosition];
		bool isDigit = character >= '0' && character <= '9';
		if (!isDigit && character != '.' && character != 'e' && character != 'E'
			&& character != '+' && character != '-') {
			break;
		}
		if (isDigit)
			haveDigit = true;
		fPosition++;
	}

	if (!haveDigit)
		return _Fail(_error, "bad number");

	_value = JsonValue::MakeNumber(fText.substr(start, fPosition - start));
	return true;
}


/*static*/ void
JsonParser::_AppendUtf8(std::string& output, uint32 codePoint)
{
	if (codePoint < 0x80) {
		output += static_cast<char>(codePoint);
	} else if (codePoint < 0x800) {
		output += static_cast<char>(0xC0 | (codePoint >> 6));
		output += static_cast<char>(0x80 | (codePoint & 0x3F));
	} else if (codePoint < 0x10000) {
		output += static_cast<char>(0xE0 | (codePoint >> 12));
		output += static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
		output += static_cast<char>(0x80 | (codePoint & 0x3F));
	} else {
		output += static_cast<char>(0xF0 | (codePoint >> 18));
		output += static_cast<char>(0x80 | ((codePoint >> 12) & 0x3F));
		output += static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
		output += static_cast<char>(0x80 | (codePoint & 0x3F));
	}
}


bool
JsonParser::_ParseHex4(uint32& _codePoint)
{
	if (fPosition + 4 > fText.size())
		return false;

	uint32 codePoint = 0;
	for (int32 i = 0; i < 4; i++) {
		char character = fText[fPosition++];
		codePoint <<= 4;
		if (character >= '0' && character <= '9')
			codePoint |= character - '0';
		else if (character >= 'a' && character <= 'f')
			codePoint |= character - 'a' + 10;
		else if (character >= 'A' && character <= 'F')
			codePoint |= character - 'A' + 10;
		else
			return false;
	}

	_codePoint = codePoint;
	return true;
}


bool
JsonParser::_ParseString(std::string& _string, std::string& _error)
{
	// skip the opening quote
	fPosition++;

	while (fPosition < fText.size()) {
		char character = fText[fPosition++];
		if (character == '"')
			return true;
		if (character != '\\') {
			_string += character;
			continue;
		}

		if (fPosition >= fText.size())
			break;

		char escape = fText[fPosition++];
		switch (escape) {
			case '"':
				_string += '"';
				break;
			case '\\':
				_string += '\\';
				break;
			case '/':
				_string += '/';
				break;
			case 'b':
				_string += '\b';
				break;
			case 'f':
				_string += '\f';
				break;
			case 'n':
				_string += '\n';
				break;
			case 'r':
				_string += '\r';
				break;
			case 't':
				_string += '\t';
				break;
			case 'u':
			{
				uint32 codePoint;
				if (!_ParseHex4(codePoint))
					return _Fail(_error, "bad \\u escape");

				if (codePoint >= 0xD800 && codePoint <= 0xDBFF
					&& fText.compare(fPosition, 2, "\\u") == 0) {
					fPosition += 2;
					uint32 lowSurrogate;
					if (!_ParseHex4(lowSurrogate) || lowSurrogate < 0xDC00
						|| lowSurrogate > 0xDFFF) {
						return _Fail(_error, "bad surrogate pair");
					}
					codePoint = 0x10000 + ((codePoint - 0xD800) << 10)
						+ (lowSurrogate - 0xDC00);
				}
				_AppendUtf8(_string, codePoint);
				break;
			}
			default:
				return _Fail(_error, "bad escape");
		}
	}

	return _Fail(_error, "unterminated string");
}


bool
JsonParser::_ParseArray(JsonValue& _value, std::string& _error)
{
	if (++fDepth > kMaxNestingDepth)
		return _Fail(_error, "nesting too deep");

	fPosition++;
	_value = JsonValue::MakeArray();

	_SkipWhitespace();
	if (fPosition < fText.size() && fText[fPosition] == ']') {
		fPosition++;
		fDepth--;
		return true;
	}

	while (true) {
		_SkipWhitespace();
		JsonValue item;
		if (!_ParseValue(item, _error))
			return false;
		_value.Append(item);

		_SkipWhitespace();
		if (fPosition >= fText.size())
			return _Fail(_error, "unterminated array");

		char character = fText[fPosition++];
		if (character == ']')
			break;
		if (character != ',')
			return _Fail(_error, "expected ',' or ']'");
	}

	fDepth--;
	return true;
}


bool
JsonParser::_ParseObject(JsonValue& _value, std::string& _error)
{
	if (++fDepth > kMaxNestingDepth)
		return _Fail(_error, "nesting too deep");

	fPosition++;
	_value = JsonValue::MakeObject();

	_SkipWhitespace();
	if (fPosition < fText.size() && fText[fPosition] == '}') {
		fPosition++;
		fDepth--;
		return true;
	}

	while (true) {
		_SkipWhitespace();
		if (fPosition >= fText.size() || fText[fPosition] != '"')
			return _Fail(_error, "expected key");

		std::string key;
		if (!_ParseString(key, _error))
			return false;

		_SkipWhitespace();
		if (fPosition >= fText.size() || fText[fPosition] != ':')
			return _Fail(_error, "expected ':'");
		fPosition++;

		_SkipWhitespace();
		JsonValue value;
		if (!_ParseValue(value, _error))
			return false;
		_value.Set(key, value);

		_SkipWhitespace();
		if (fPosition >= fText.size())
			return _Fail(_error, "unterminated object");

		char character = fText[fPosition++];
		if (character == '}')
			break;
		if (character != ',')
			return _Fail(_error, "expected ',' or '}'");
	}

	fDepth--;
	return true;
}

}	// namespace


/*static*/ bool
JsonValue::Parse(const std::string& text, JsonValue& _value, std::string* _error)
{
	std::string error;
	JsonParser parser(text);
	if (parser.ParseDocument(_value, error))
		return true;

	if (_error != NULL)
		*_error = error;
	return false;
}
