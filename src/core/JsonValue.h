/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef JSON_VALUE_H
#define JSON_VALUE_H


#include <map>
#include <string>
#include <vector>

#include "CoreDefs.h"


// Minimal JSON value, parser and serializer without external dependencies.
// Numbers are kept as their source text: money never goes through binary
// floating point.
class JsonValue {
public:
	enum Type {
		kNull,
		kBool,
		kNumber,
		kString,
		kArray,
		kObject
	};

								JsonValue();

	static	JsonValue			MakeBool(bool value);
	static	JsonValue			MakeNumber(const std::string& text);
	static	JsonValue			MakeNumber(int64 value);
	static	JsonValue			MakeString(const std::string& value);
	static	JsonValue			MakeArray();
	static	JsonValue			MakeObject();

			Type				GetType() const { return fType; }
			bool				IsNull() const { return fType == kNull; }
			bool				IsObject() const { return fType == kObject; }
			bool				IsArray() const { return fType == kArray; }
			bool				IsString() const { return fType == kString; }

			bool				AsBool(bool fallback = false) const;
			int64				AsInt(int64 fallback = 0) const;
			const std::string&	AsString() const;
			const std::string&	NumberText() const { return fText; }

			// Get() on a missing key or a non-object returns a shared null.
			const JsonValue&	Get(const std::string& key) const;
			bool				Has(const std::string& key) const;
			JsonValue&			Set(const std::string& key, const JsonValue& value);
			const std::map<std::string, JsonValue>& Members() const
									{ return fObject; }

			size_t				Size() const;
			const JsonValue&	At(size_t index) const;
			JsonValue&			Append(const JsonValue& value);

			// Never emits raw newlines (needed by the socket framing).
			std::string			Serialize() const;

	static	bool				Parse(const std::string& text, JsonValue& _value,
									std::string* _error = NULL);

private:
			void				_Serialize(std::string& output) const;

private:
			Type				fType;
			bool				fBool;
			std::string			fText;
			std::vector<JsonValue> fArray;
			std::map<std::string, JsonValue> fObject;
};


std::string JsonEscape(const std::string& text);


#endif	// JSON_VALUE_H
