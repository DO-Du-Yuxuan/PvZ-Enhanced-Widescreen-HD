/*
 * Portions of this file are based on the PopCap Games Framework
 * Copyright (C) 2005-2009 PopCap Games, Inc.
 *
 * Copyright (C) 2026 Zhou Qiankang <wszqkzqk@qq.com>
 *
 * SPDX-License-Identifier: LGPL-3.0-or-later AND LicenseRef-PopCap
 *
 * This file is part of PvZ-Portable.
 *
 * PvZ-Portable is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * PvZ-Portable is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with PvZ-Portable. If not, see <https://www.gnu.org/licenses/>.
 */

#include "ImageFont.h"
#include "Graphics.h"
#include "Image.h"
#include "SexyAppBase.h"
#include "MemoryImage.h"
#include "graphics/GLImage.h"
#ifdef _WIN32
#include "graphics/GLInterface.h"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <unordered_map>
#include <cmath>
#endif
#include <algorithm>
#include <mutex>
#include <format>
#include "fcaseopen/fcaseopen.h"

using namespace Sexy;

DataElement::DataElement() :
	mIsList(false)
{
}

DataElement::~DataElement() = default;

SingleDataElement::SingleDataElement()
{
	mIsList = false;
}

SingleDataElement::SingleDataElement(const std::string theString) :
	mString(theString)
{
	mIsList = false;
}

SingleDataElement::~SingleDataElement() = default;

DataElement* SingleDataElement::Duplicate()
{
	SingleDataElement* aSingleDataElement = new SingleDataElement(*this);
	return aSingleDataElement;
}

ListDataElement::ListDataElement()
{
	mIsList = true;
}

ListDataElement::~ListDataElement() = default;

ListDataElement::ListDataElement(const ListDataElement& theListDataElement)
{
	mIsList = true;
	for (uint32_t i = 0; i < theListDataElement.mElementVector.size(); i++)
		mElementVector.emplace_back(theListDataElement.mElementVector[i]->Duplicate());
}

ListDataElement& ListDataElement::operator=(const ListDataElement& theListDataElement)
{
	if (this == &theListDataElement)
		return *this;

	mElementVector.clear();

	for (uint32_t i = 0; i < theListDataElement.mElementVector.size(); i++)
		mElementVector.emplace_back(theListDataElement.mElementVector[i]->Duplicate());

	return *this;
}

DataElement* ListDataElement::Duplicate()
{
	ListDataElement* aListDataElement = new ListDataElement(*this);
	return aListDataElement;
}

CharData::CharData()
{
	mWidth = 0;
	mOrder = 0;
}

FontLayer::FontLayer(FontData* theFontData)
{
	mFontData = theFontData;
	mDrawMode = -1;
	mSpacing = 0;
	mPointSize = 0;
	mAscent = 0;
	mAscentPadding = 0;
	mMinPointSize = -1;
	mMaxPointSize = -1;
	mHeight = 0;
	mDefaultHeight = 0;
	mColorMult = Color::White;
	mColorAdd = Color(0, 0, 0, 0);
	mLineSpacingOffset = 0;
	mBaseOrder = 0;
}

FontLayer::FontLayer(const FontLayer& theFontLayer) :
	mFontData(theFontLayer.mFontData),
	mRequiredTags(theFontLayer.mRequiredTags),
	mExcludedTags(theFontLayer.mExcludedTags),
	mCharDataMap(theFontLayer.mCharDataMap),
	mColorMult(theFontLayer.mColorMult),
	mColorAdd(theFontLayer.mColorAdd),
	mImage(theFontLayer.mImage),
	mDrawMode(theFontLayer.mDrawMode),
	mOffset(theFontLayer.mOffset),
	mSpacing(theFontLayer.mSpacing),
	mMinPointSize(theFontLayer.mMinPointSize),
	mMaxPointSize(theFontLayer.mMaxPointSize),
	mPointSize(theFontLayer.mPointSize),
	mAscent(theFontLayer.mAscent),
	mAscentPadding(theFontLayer.mAscentPadding),
	mHeight(theFontLayer.mHeight),
	mDefaultHeight(theFontLayer.mDefaultHeight),
	mLineSpacingOffset(theFontLayer.mLineSpacingOffset),
	mBaseOrder(theFontLayer.mBaseOrder),
	// @Minerscale mUseAlphaCorrection wasn't initialised in the copy constructor causing UB
	mUseAlphaCorrection(theFontLayer.mUseAlphaCorrection)
{
	for (auto anItr = theFontLayer.mCharDataMap.begin(); anItr != theFontLayer.mCharDataMap.end(); anItr++)
	{
		mCharDataMap.insert(CharDataMap::value_type(anItr->first, anItr->second));
	}
}

CharData* FontLayer::GetCharData(char32_t theChar)
{
	auto anItr = mCharDataMap.find(theChar);
	if (anItr == mCharDataMap.end())
	{
		anItr = mCharDataMap.insert(CharDataMap::value_type(theChar, CharData())).first;
	}

	return &anItr->second;
}

FontData::FontData()
{
	mInitialized = false;

	mApp = nullptr;
	mRefCount = 0;
	mDefaultPointSize = 0;
}

FontData::~FontData() = default;

void FontData::Ref()
{
	mRefCount++;
}

void FontData::DeRef()
{
	if (--mRefCount == 0)
	{
		delete this;
	}
}

bool FontData::Error(const std::string& theError)
{
	if (mApp != nullptr)
	{
		std::string anErrorString = mFontErrorHeader + theError;

		if (mCurrentLine.length() > 0)
		{
			anErrorString += " on Line " + std::format("{}:\r\n\r\n", mCurrentLineNum) + mCurrentLine;
		}

		mApp->Popup(anErrorString);
	}

	return false;
}

bool FontData::DataToLayer(DataElement* theSource, FontLayer** theFontLayer)
{
	*theFontLayer = nullptr;

	if (theSource->mIsList)
		return false;

	std::string aLayerName = StringToUpper(((SingleDataElement*)theSource)->mString);

	FontLayerMap::iterator anItr = mFontLayerMap.find(aLayerName);
	if (anItr == mFontLayerMap.end())
	{
		Error("Undefined Layer");
		return false;
	}

	*theFontLayer = anItr->second;

	return true;
}

bool FontData::GetColorFromDataElement(DataElement* theElement, Color& theColor)
{
	if (theElement->mIsList)
	{
		DoubleVector aFactorVector;
		if (!DataToDoubleVector(theElement, &aFactorVector) || (aFactorVector.size() != 4))
			return false;

		theColor = Color(
			(int)(aFactorVector[0] * 255),
			(int)(aFactorVector[1] * 255),
			(int)(aFactorVector[2] * 255),
			(int)(aFactorVector[3] * 255));

		return true;
	}

	int aColor = 0;
	if (!StringToInt(((SingleDataElement*)theElement)->mString, &aColor))
		return false;

	theColor = aColor;
	return true;
}


static char32_t UTF8CharToUTF32Char(const std::string &theString)
{
	char32_t aChar;
	size_t aOffset = 0;
	if (UTF8DecodeNext(theString, aOffset, aChar) && aOffset == theString.size())
		return aChar;

	return 0; // Invalid character
}

static bool UTF8PairToUTF32Pair(const std::string& theString, char32_t& firstChar, char32_t& secondChar)
{
	size_t aOffset = 0;
	if (!UTF8DecodeNext(theString, aOffset, firstChar))
		return false;
	if (!UTF8DecodeNext(theString, aOffset, secondChar))
		return false;
	return aOffset == theString.size();
}

bool FontData::HandleCommand(const ListDataElement& theParams)
{
	std::string aCmd = ((SingleDataElement*)theParams.mElementVector[0].get())->mString;

	bool invalidNumParams = false;
	bool invalidParamFormat = false;
	bool literalError = false;
	bool sizeMismatch = false;

	if (strcasecmp(aCmd.c_str(), "Define") == 0)
	{
		if (theParams.mElementVector.size() == 3)
		{
			if (!theParams.mElementVector[1]->mIsList)
			{
				std::string aDefineName = StringToUpper(((SingleDataElement*)theParams.mElementVector[1].get())->mString);

				if (!IsImmediate(aDefineName))
				{
					DataElementMap::iterator anItr = mDefineMap.find(aDefineName);
					if (anItr != mDefineMap.end())
						mDefineMap.erase(anItr);

					if (theParams.mElementVector[2]->mIsList)
					{
						auto aValues = std::make_unique<ListDataElement>();
						if (!GetValues(((ListDataElement*)theParams.mElementVector[2].get()), aValues.get()))
							return false;

						mDefineMap.insert(DataElementMap::value_type(aDefineName, std::move(aValues)));
					}
					else
					{
						SingleDataElement* aDefParam = (SingleDataElement*)theParams.mElementVector[2].get();

						DataElement* aDerefVal = Dereference(aDefParam->mString);

						if (aDerefVal)
							mDefineMap.insert(DataElementMap::value_type(aDefineName, aDerefVal->Duplicate()));
						else
							mDefineMap.insert(DataElementMap::value_type(aDefineName, aDefParam->Duplicate()));
					}
				}
				else
					invalidParamFormat = true;
			}
			else
				invalidParamFormat = true;
		}
		else
			invalidNumParams = true;
	}
	else if (strcasecmp(aCmd.c_str(), "CreateHorzSpanRectList") == 0)
	{
		if (theParams.mElementVector.size() == 4)
		{
			std::vector<int> aRectIntVector;
			std::vector<int> aWidthsVector;

			if ((!theParams.mElementVector[1]->mIsList) &&
				(DataToIntVector(theParams.mElementVector[2].get(), &aRectIntVector)) &&
				(aRectIntVector.size() == 4) &&
				(DataToIntVector(theParams.mElementVector[3].get(), &aWidthsVector)))
			{
				std::string aDefineName = StringToUpper(((SingleDataElement*)theParams.mElementVector[1].get())->mString);

				int aXPos = 0;

				auto aRectList = std::make_unique<ListDataElement>();

				for (uint32_t aWidthNum = 0; aWidthNum < aWidthsVector.size(); aWidthNum++)
				{
					ListDataElement* aRectElement = new ListDataElement();
					aRectList->mElementVector.emplace_back(aRectElement);

					aRectElement->mElementVector.push_back(std::make_unique<SingleDataElement>(std::to_string(aRectIntVector[0] + aXPos)));

					aRectElement->mElementVector.push_back(std::make_unique<SingleDataElement>(std::to_string(aRectIntVector[1])));

					aRectElement->mElementVector.push_back(std::make_unique<SingleDataElement>(std::to_string(aWidthsVector[aWidthNum])));

					aRectElement->mElementVector.push_back(std::make_unique<SingleDataElement>(std::to_string(aRectIntVector[3])));

					aXPos += aWidthsVector[aWidthNum];
				}

				DataElementMap::iterator anItr = mDefineMap.find(aDefineName);
				if (anItr != mDefineMap.end())
					mDefineMap.erase(anItr);

				mDefineMap.insert(DataElementMap::value_type(aDefineName, std::move(aRectList)));
			}
			else
				invalidParamFormat = true;
		}
		else
			invalidNumParams = true;
	}
	else if (strcasecmp(aCmd.c_str(), "SetDefaultPointSize") == 0)
	{
		if (theParams.mElementVector.size() == 2)
		{
			int aPointSize;

			if ((!theParams.mElementVector[1]->mIsList) &&
				(StringToInt(((SingleDataElement*)theParams.mElementVector[1].get())->mString, &aPointSize)))
			{
				mDefaultPointSize = aPointSize;
			}
			else
				invalidParamFormat = true;
		}
		else
			invalidNumParams = true;
	}
	else if (strcasecmp(aCmd.c_str(), "SetCharMap") == 0)
	{
		if (theParams.mElementVector.size() == 3)
		{
			std::vector<std::string> aFromVector;
			std::vector<std::string> aToVector;

			if ((DataToStringVector(theParams.mElementVector[1].get(), &aFromVector)) &&
				(DataToStringVector(theParams.mElementVector[2].get(), &aToVector)))
			{
				if (aFromVector.size() == aToVector.size())
				{
					for (uint32_t aMapIdx = 0; aMapIdx < aFromVector.size(); aMapIdx++)
					{
						if ((aFromVector[aMapIdx].length() == 1) && (aToVector[aMapIdx].length() == 1))
						{
							mCharMap.insert(CharMap::value_type(aFromVector[aMapIdx][0], aToVector[aMapIdx][0]));
						}
						else
							invalidParamFormat = true;
					}
				}
				else
					sizeMismatch = true;
			}
			else
				invalidParamFormat = true;
		}
		else
			invalidNumParams = true;
	}
	else if (strcasecmp(aCmd.c_str(), "CreateLayer") == 0)
	{
		if (theParams.mElementVector.size() == 2)
		{
			if (!theParams.mElementVector[1]->mIsList)
			{
				std::string aLayerName = StringToUpper(((SingleDataElement*)theParams.mElementVector[1].get())->mString);

				mFontLayerList.push_back(FontLayer(this));
				FontLayer* aFontLayer = &mFontLayerList.back();

				if (!mFontLayerMap.insert(FontLayerMap::value_type(aLayerName, aFontLayer)).second)
				{
					Error("Layer Already Exists");
				}
			}
			else
				invalidParamFormat = true;
		}
		else
			invalidNumParams = true;
	}
	else if (strcasecmp(aCmd.c_str(), "CreateLayerFrom") == 0)
	{
		if (theParams.mElementVector.size() == 3)
		{
			FontLayer* aSourceLayer;

			if ((!theParams.mElementVector[1]->mIsList) && (DataToLayer(theParams.mElementVector[2].get(), &aSourceLayer)))
			{
				std::string aLayerName = StringToUpper(((SingleDataElement*)theParams.mElementVector[1].get())->mString);

				mFontLayerList.push_back(FontLayer(*aSourceLayer));
				FontLayer* aFontLayer = &mFontLayerList.back();

				if (!mFontLayerMap.insert(FontLayerMap::value_type(aLayerName, aFontLayer)).second)
				{
					Error("Layer Already Exists");
				}
			}
			else
				invalidParamFormat = true;
		}
		else
			invalidNumParams = true;
	}
	else if (strcasecmp(aCmd.c_str(), "LayerRequireTags") == 0)
	{
		if (theParams.mElementVector.size() == 3)
		{
			FontLayer* aLayer;
			std::vector<std::string> aStringVector;

			if ((DataToLayer(theParams.mElementVector[1].get(), &aLayer)) &&
				(DataToStringVector(theParams.mElementVector[2].get(), &aStringVector)))
			{
				for (uint32_t i = 0; i < aStringVector.size(); i++)
					aLayer->mRequiredTags.push_back(StringToUpper(aStringVector[i]));
			}
			else
				invalidParamFormat = true;
		}
		else
			invalidNumParams = true;
	}
	else if (strcasecmp(aCmd.c_str(), "LayerExcludeTags") == 0)
	{
		if (theParams.mElementVector.size() == 3)
		{
			FontLayer* aLayer;
			std::vector<std::string> aStringVector;

			if ((DataToLayer(theParams.mElementVector[1].get(), &aLayer)) &&
				(DataToStringVector(theParams.mElementVector[2].get(), &aStringVector)))
			{
				for (uint32_t i = 0; i < aStringVector.size(); i++)
					aLayer->mExcludedTags.push_back(StringToUpper(aStringVector[i]));
			}
			else
				invalidParamFormat = true;
		}
		else
			invalidNumParams = true;
	}
	else if (strcasecmp(aCmd.c_str(), "LayerPointRange") == 0)
	{
		if (theParams.mElementVector.size() == 4)
		{
			FontLayer* aLayer;
			if ((DataToLayer(theParams.mElementVector[1].get(), &aLayer)) &&
				(!theParams.mElementVector[2]->mIsList) &&
				(!theParams.mElementVector[3]->mIsList))
			{
				int aMinPointSize;
				int aMaxPointSize;

				if ((StringToInt(((SingleDataElement*)theParams.mElementVector[2].get())->mString, &aMinPointSize)) &&
					(StringToInt(((SingleDataElement*)theParams.mElementVector[3].get())->mString, &aMaxPointSize)))
				{
					aLayer->mMinPointSize = aMinPointSize;
					aLayer->mMaxPointSize = aMaxPointSize;
				}
				else
					invalidParamFormat = true;
			}
			else
				invalidParamFormat = true;
		}
		else
			invalidNumParams = true;
	}
	else if (strcasecmp(aCmd.c_str(), "LayerSetPointSize") == 0)
	{
		if (theParams.mElementVector.size() == 3)
		{
			FontLayer* aLayer;
			if ((DataToLayer(theParams.mElementVector[1].get(), &aLayer)) &&
				(!theParams.mElementVector[2]->mIsList))
			{
				int aPointSize;
				if (StringToInt(((SingleDataElement*)theParams.mElementVector[2].get())->mString, &aPointSize))
				{
					aLayer->mPointSize = aPointSize;
				}
				else
					invalidParamFormat = true;
			}
			else
				invalidParamFormat = true;
		}
		else
			invalidNumParams = true;
	}
	else if (strcasecmp(aCmd.c_str(), "LayerSetHeight") == 0)
	{
		if (theParams.mElementVector.size() == 3)
		{
			FontLayer* aLayer;
			if ((DataToLayer(theParams.mElementVector[1].get(), &aLayer)) &&
				(!theParams.mElementVector[2]->mIsList))
			{
				int aHeight;
				if (StringToInt(((SingleDataElement*)theParams.mElementVector[2].get())->mString, &aHeight))
				{
					aLayer->mHeight = aHeight;
				}
				else
					invalidParamFormat = true;
			}
			else
				invalidParamFormat = true;
		}
		else
			invalidNumParams = true;
	}
	else if (strcasecmp(aCmd.c_str(), "LayerSetImage") == 0)
	{
		if (theParams.mElementVector.size() == 3)
		{
			FontLayer* aLayer;
			std::string aFileNameString;

			if ((DataToLayer(theParams.mElementVector[1].get(), &aLayer)) &&
				(DataToString(theParams.mElementVector[2].get(), &aFileNameString)))
			{
				std::string aFileName = GetPathFrom(aFileNameString, GetFileDir(mSourceFile));

				bool isNew;
				SharedImageRef anImage = mApp->GetSharedImage(aFileName, "", &isNew);

				if ((Image*)anImage != nullptr)
				{
					if (isNew)
						anImage->Palletize();
					aLayer->mImage = anImage;
				}
				else
				{
					Error("Failed to Load Image");
					return false;
				}
			}
			else
				invalidParamFormat = true;
		}
		else
			invalidNumParams = true;
	}
	else if (strcasecmp(aCmd.c_str(), "LayerSetDrawMode") == 0)
	{
		if (theParams.mElementVector.size() == 3)
		{
			FontLayer* aLayer;
			if ((DataToLayer(theParams.mElementVector[1].get(), &aLayer)) && (!theParams.mElementVector[2]->mIsList))
			{
				int anDrawMode;
				if ((StringToInt(((SingleDataElement*)theParams.mElementVector[2].get())->mString, &anDrawMode)) &&
					(anDrawMode >= 0) && (anDrawMode <= 1))
				{
					aLayer->mDrawMode = anDrawMode;
				}
				else
					invalidParamFormat = true;
			}
			else
				invalidParamFormat = true;
		}
		else
			invalidNumParams = true;
	}
	else if (strcasecmp(aCmd.c_str(), "LayerSetColorMult") == 0)
	{
		if (theParams.mElementVector.size() == 3)
		{
			FontLayer* aLayer;
			if (DataToLayer(theParams.mElementVector[1].get(), &aLayer))
			{
				if (!GetColorFromDataElement(theParams.mElementVector[2].get(), aLayer->mColorMult))
					invalidParamFormat = true;
			}
			else
				invalidParamFormat = true;
		}
		else
			invalidNumParams = true;
	}
	else if (strcasecmp(aCmd.c_str(), "LayerSetColorAdd") == 0)
	{
		if (theParams.mElementVector.size() == 3)
		{
			FontLayer* aLayer;
			if (DataToLayer(theParams.mElementVector[1].get(), &aLayer))
			{
				if (!GetColorFromDataElement(theParams.mElementVector[2].get(), aLayer->mColorAdd))
					invalidParamFormat = true;
			}
			else
				invalidParamFormat = true;
		}
		else
			invalidNumParams = true;
	}
	else if (strcasecmp(aCmd.c_str(), "LayerSetAscent") == 0)
	{
		if (theParams.mElementVector.size() == 3)
		{
			FontLayer* aLayer;
			if ((DataToLayer(theParams.mElementVector[1].get(), &aLayer)) &&
				(!theParams.mElementVector[2]->mIsList))
			{
				int anAscent;
				if (StringToInt(((SingleDataElement*)theParams.mElementVector[2].get())->mString, &anAscent))
				{
					aLayer->mAscent = anAscent;
				}
				else
					invalidParamFormat = true;
			}
			else
				invalidParamFormat = true;
		}
		else
			invalidNumParams = true;
	}
	else if (strcasecmp(aCmd.c_str(), "LayerSetAscentPadding") == 0)
	{
		if (theParams.mElementVector.size() == 3)
		{
			FontLayer* aLayer;
			if ((DataToLayer(theParams.mElementVector[1].get(), &aLayer)) &&
				(!theParams.mElementVector[2]->mIsList))
			{
				int anAscent;
				if (StringToInt(((SingleDataElement*)theParams.mElementVector[2].get())->mString, &anAscent))
				{
					aLayer->mAscentPadding = anAscent;
				}
				else
					invalidParamFormat = true;
			}
			else
				invalidParamFormat = true;
		}
		else
			invalidNumParams = true;
	}
	else if (strcasecmp(aCmd.c_str(), "LayerSetLineSpacingOffset") == 0)
	{
		if (theParams.mElementVector.size() == 3)
		{
			FontLayer* aLayer;
			if ((DataToLayer(theParams.mElementVector[1].get(), &aLayer)) &&
				(!theParams.mElementVector[2]->mIsList))
			{
				int anAscent;
				if (StringToInt(((SingleDataElement*)theParams.mElementVector[2].get())->mString, &anAscent))
				{
					aLayer->mLineSpacingOffset = anAscent;
				}
				else
					invalidParamFormat = true;
			}
			else
				invalidParamFormat = true;
		}
		else
			invalidNumParams = true;
	}
	else if (strcasecmp(aCmd.c_str(), "LayerSetOffset") == 0)
	{
		if (theParams.mElementVector.size() == 3)
		{
			FontLayer* aLayer;
			std::vector<int> anOffset;

			if ((DataToLayer(theParams.mElementVector[1].get(), &aLayer)) && (DataToIntVector(theParams.mElementVector[2].get(), &anOffset)) && (anOffset.size() == 2))
			{
				aLayer->mOffset.mX = anOffset[0];
				aLayer->mOffset.mY = anOffset[1];
			}
			else
				invalidParamFormat = true;
		}
		else
			invalidNumParams = true;
	}
	else if (strcasecmp(aCmd.c_str(), "LayerSetCharWidths") == 0)
	{
		if (theParams.mElementVector.size() == 4)
		{
			FontLayer* aLayer;
			std::vector<std::string> aCharsVector;
			std::vector<int> aCharWidthsVector;

			if ((DataToLayer(theParams.mElementVector[1].get(), &aLayer)) &&
				(DataToStringVector(theParams.mElementVector[2].get(), &aCharsVector)) &&
				(DataToIntVector(theParams.mElementVector[3].get(), &aCharWidthsVector)))
			{
				if (aCharsVector.size() == aCharWidthsVector.size())
				{
					for (uint32_t i = 0; i < aCharsVector.size(); i++)
					{
						char32_t first_char = UTF8CharToUTF32Char(aCharsVector[i]);
						aLayer->GetCharData(first_char)->mWidth = aCharWidthsVector[i];
					}
				}
				else
					sizeMismatch = true;
			}
			else
				invalidParamFormat = true;
		}
		else
			invalidNumParams = true;
	}
	else if (strcasecmp(aCmd.c_str(), "LayerSetSpacing") == 0)
	{
		if (theParams.mElementVector.size() == 3)
		{
			FontLayer* aLayer;
			std::vector<int> anOffset;

			if ((DataToLayer(theParams.mElementVector[1].get(), &aLayer)) &&
				(!theParams.mElementVector[2]->mIsList))
			{
				int aSpacing;

				if (StringToInt(((SingleDataElement*)theParams.mElementVector[2].get())->mString, &aSpacing))
				{
					aLayer->mSpacing = aSpacing;
				}
				else
					invalidParamFormat = true;
			}
			else
				invalidParamFormat = true;
		}
		else
			invalidNumParams = true;
	}
	else if (strcasecmp(aCmd.c_str(), "LayerSetImageMap") == 0)
	{
		if (theParams.mElementVector.size() == 4)
		{
			FontLayer* aLayer;
			std::vector<std::string> aCharsVector;
			ListDataElement aRectList;

			if ((DataToLayer(theParams.mElementVector[1].get(), &aLayer)) &&
				(DataToStringVector(theParams.mElementVector[2].get(), &aCharsVector)) &&
				(DataToList(theParams.mElementVector[3].get(), &aRectList)))
			{
				if (aCharsVector.size() == aRectList.mElementVector.size())
				{
					if ((Image*)aLayer->mImage != nullptr)
					{
						int anImageWidth = aLayer->mImage->GetWidth();
						int anImageHeight = aLayer->mImage->GetHeight();

						for (uint32_t i = 0; i < aCharsVector.size(); i++)
						{
							std::vector<int> aRectElement;
							char32_t first_char = UTF8CharToUTF32Char(aCharsVector[i]);

							if ((DataToIntVector(aRectList.mElementVector[i].get(), &aRectElement)) &&
								(aRectElement.size() == 4))

							{
								Rect aRect = Rect(aRectElement[0], aRectElement[1], aRectElement[2], aRectElement[3]);

								if ((aRect.mX < 0) || (aRect.mY < 0) ||
									(aRect.mX + aRect.mWidth > anImageWidth) || (aRect.mY + aRect.mHeight > anImageHeight))
								{
									Error("Image rectangle out of bounds " + std::to_string(aRect.mX) + " " + std::to_string(aRect.mY) + " " + std::to_string(aRect.mWidth) + " " + std::to_string(aRect.mHeight) + " - " + std::to_string(anImageWidth) + " " + std::to_string(anImageHeight));
									return false;
								}

								aLayer->GetCharData(first_char)->mImageRect = aRect;
							}
							else
								invalidParamFormat = true;
						}

						aLayer->mDefaultHeight = 0;
						for (auto anItr = aLayer->mCharDataMap.begin(); anItr != aLayer->mCharDataMap.end(); anItr++)
						{
							CharData& aCharData = anItr->second;
							aLayer->mDefaultHeight = std::max(aLayer->mDefaultHeight, aCharData.mImageRect.mHeight + aCharData.mOffset.mY);
						}
					}
					else
					{
						Error("Layer image not set");
						return false;
					}
				}
				else
					sizeMismatch = true;
			}
			else
				invalidParamFormat = true;
		}
		else
			invalidNumParams = true;
	}
	else if (strcasecmp(aCmd.c_str(), "LayerSetCharOffsets") == 0)
	{
		if (theParams.mElementVector.size() == 4)
		{
			FontLayer* aLayer;
			std::vector<std::string> aCharsVector = std::vector<std::string>();
			ListDataElement aRectList = ListDataElement();

			if ((DataToLayer(theParams.mElementVector[1].get(), &aLayer)) &&
				(DataToStringVector(theParams.mElementVector[2].get(), &aCharsVector)) &&
				(DataToList(theParams.mElementVector[3].get(), &aRectList)))
			{
				if (aCharsVector.size() == aRectList.mElementVector.size())
				{
					for (uint32_t i = 0; i < aCharsVector.size(); i++)
					{
						std::vector<int> aRectElement = std::vector<int>();
						char32_t first_char = UTF8CharToUTF32Char(aCharsVector[i]);

						if ((DataToIntVector(aRectList.mElementVector[i].get(), &aRectElement)) &&
							(aRectElement.size() == 2))
						{
							aLayer->GetCharData(first_char)->mOffset = Point(aRectElement[0], aRectElement[1]);
						}
						else {
							invalidParamFormat = true;
						}
					}
				}
				else
					sizeMismatch = true;
			}
			else
				invalidParamFormat = true;
		}
		else
			invalidNumParams = true;
	}
	else if (strcasecmp(aCmd.c_str(), "LayerSetKerningPairs") == 0)
	{
		if (theParams.mElementVector.size() == 4)
		{
			FontLayer* aLayer;
			std::vector<std::string> aPairsVector;
			std::vector<int> anOffsetsVector;

			if ((DataToLayer(theParams.mElementVector[1].get(), &aLayer)) &&
				(DataToStringVector(theParams.mElementVector[2].get(), &aPairsVector)) &&
				(DataToIntVector(theParams.mElementVector[3].get(), &anOffsetsVector)))
			{
				if (aPairsVector.size() == anOffsetsVector.size())
				{
					for (uint32_t i = 0; i < aPairsVector.size(); i++)
					{
						char32_t firstChar = 0;
						char32_t secondChar = 0;
						if (UTF8PairToUTF32Pair(aPairsVector[i], firstChar, secondChar))
						{
							aLayer->GetCharData(firstChar)->mKerningOffsets[secondChar] = anOffsetsVector[i];
						}
						else
							invalidParamFormat = true;
					}
				}
				else
					sizeMismatch = true;
			}
			else
				invalidParamFormat = true;
		}
		else
			invalidNumParams = true;
	}
	else if (strcasecmp(aCmd.c_str(), "LayerSetBaseOrder") == 0)
	{
		if (theParams.mElementVector.size() == 3)
		{
			FontLayer* aLayer;
			if ((DataToLayer(theParams.mElementVector[1].get(), &aLayer)) &&
				(!theParams.mElementVector[2]->mIsList))
			{
				int aBaseOrder;
				if (StringToInt(((SingleDataElement*)theParams.mElementVector[2].get())->mString, &aBaseOrder))
				{
					aLayer->mBaseOrder = aBaseOrder;
				}
				else
					invalidParamFormat = true;
			}
			else
				invalidParamFormat = true;
		}
		else
			invalidNumParams = true;
	}
	else if (strcasecmp(aCmd.c_str(), "LayerSetCharOrders") == 0)
	{
		if (theParams.mElementVector.size() == 4)
		{
			FontLayer* aLayer;
			std::vector<std::string> aCharsVector;
			std::vector<int> aCharOrdersVector;

			if ((DataToLayer(theParams.mElementVector[1].get(), &aLayer)) &&
				(DataToStringVector(theParams.mElementVector[2].get(), &aCharsVector)) &&
				(DataToIntVector(theParams.mElementVector[3].get(), &aCharOrdersVector)))
			{
				if (aCharsVector.size() == aCharOrdersVector.size())
				{
					for (uint32_t i = 0; i < aCharsVector.size(); i++)
					{
						if (aCharsVector[i].length() == 1)
						{
							aLayer->GetCharData(aCharsVector[i][0])->mOrder = aCharOrdersVector[i];
						}
						else
							invalidParamFormat = true;
					}
				}
				else
					sizeMismatch = true;
			}
			else
				invalidParamFormat = true;
		}
		else
			invalidNumParams = true;
	}
	else if (strcasecmp(aCmd.c_str(), "LayerSetExInfo") == 0) {}
	else
	{
		Error("Unknown Command");
		return false;
	}

	if (invalidNumParams)
	{
		Error("Invalid Number of Parameters");
		return false;
	}

	if (invalidParamFormat)
	{
		Error("Invalid Paramater Type");
		return false;
	}

	if (literalError)
	{
		Error("Undefined Value");
		return false;
	}

	if (sizeMismatch)
	{
		Error("List Size Mismatch");
		return false;
	}

	return true;
}

bool FontData::Load(SexyAppBase* theSexyApp, const std::string& theFontDescFileName)
{
	if (mInitialized)
		return false;

	bool hasErrors = false;

	mApp = theSexyApp;
	mCurrentLine = "";

	mFontErrorHeader = "Font Descriptor Error in " + theFontDescFileName + "\r\n";

	mSourceFile = theFontDescFileName;

	mInitialized = LoadDescriptor(theFontDescFileName); ;

	return !hasErrors;
}

bool FontData::LoadLegacy(Image* theFontImage, const std::string& theFontDescFileName)
{
	if (mInitialized)
		return false;

	mFontLayerList.push_back(FontLayer(this));
	FontLayer* aFontLayer = &mFontLayerList.back();

	FontLayerMap::iterator anItr = mFontLayerMap.insert(FontLayerMap::value_type("", aFontLayer)).first;
	if (anItr == mFontLayerMap.end())
		return false;

	aFontLayer->mImage = (MemoryImage*)theFontImage;
	aFontLayer->mDefaultHeight = aFontLayer->mImage->GetHeight();
	aFontLayer->mAscent = aFontLayer->mImage->GetHeight();

	int aCharPos = 0;

	// Use GetResourcePath to handle resource folder prefix
	std::string aFilePath = GetResourcePath(theFontDescFileName);
	FILE* aStream = fcaseopen(aFilePath.c_str(), "r");

	if (aStream == nullptr)
		return false;

	mSourceFile = theFontDescFileName;

	if (fscanf(aStream, "%d%d", &aFontLayer->GetCharData(' ')->mWidth, &aFontLayer->mAscent) != 2)
	{
		fclose(aStream);
		return false;
	}

	while (!feof(aStream))
	{
		char aBuf[2] = { 0, 0 }; // needed because fscanf will null terminate the string it reads
		char aChar = 0;
		int aWidth = 0;

		if (fscanf(aStream, "%1s%d", aBuf, &aWidth) != 2)
			break;
		aChar = aBuf[0];


		if (aChar == 0)
			break;

		aFontLayer->GetCharData(aChar)->mImageRect = Rect(aCharPos, 0, aWidth, aFontLayer->mImage->GetHeight());
		aFontLayer->GetCharData(aChar)->mWidth = aWidth;

		aCharPos += aWidth;
	}

	char c;

	for (c = 'A'; c <= 'Z'; c++)
		if ((aFontLayer->mCharDataMap[c].mWidth == 0) && (aFontLayer->mCharDataMap[c - 'A' + 'a'].mWidth != 0))
			mCharMap.insert(CharMap::value_type(c, c - 'A' + 'a'));

	for (c = 'a'; c <= 'z'; c++)
		if ((aFontLayer->mCharDataMap[c].mWidth == 0) && (aFontLayer->mCharDataMap[c - 'a' + 'A'].mWidth != 0))
			mCharMap.insert(CharMap::value_type(c, c - 'a' + 'A'));

	mInitialized = true;
	fclose(aStream);

	return true;
}

ActiveFontLayer::ActiveFontLayer()
{
	mScaledImage = nullptr;
}

ActiveFontLayer::ActiveFontLayer(const ActiveFontLayer& theActiveFontLayer) :
	mBaseFontLayer(theActiveFontLayer.mBaseFontLayer),
	mScaledImage(theActiveFontLayer.mScaledImage)
{
	if (theActiveFontLayer.mOwnedScaledImage != nullptr)
	{
		mOwnedScaledImage.reset(mBaseFontLayer->mFontData->mApp->CopyImage(mScaledImage));
		mScaledImage = mOwnedScaledImage.get();
	}

	for (auto anItr = theActiveFontLayer.mScaledCharImageRects.begin(); anItr != theActiveFontLayer.mScaledCharImageRects.end(); anItr++)
	{
		mScaledCharImageRects.insert(CharRectMap::value_type(anItr->first, anItr->second));
	}
}

ActiveFontLayer::~ActiveFontLayer() = default;

ImageFont::ImageFont(SexyAppBase* theSexyApp, const std::string& theFontDescFileName)
{
	mScale = 1.0;
	mFontData = new FontData();
	mFontData->Ref();
	mFontData->Load(theSexyApp, theFontDescFileName);
	mPointSize = mFontData->mDefaultPointSize;
	GenerateActiveFontLayers();
	mActiveListValid = true;
	mForceScaledImagesWhite = false;
}

ImageFont::ImageFont(Image* theFontImage)
{
	mScale = 1.0;
	mFontData = new FontData();
	mFontData->Ref();
	mFontData->mInitialized = true;
	mPointSize = mFontData->mDefaultPointSize;
	mActiveListValid = false;
	mForceScaledImagesWhite = false;

	mFontData->mFontLayerList.push_back(FontLayer(mFontData));
	FontLayer* aFontLayer = &mFontData->mFontLayerList.back();

	// Weird stray .first
	(void)mFontData->mFontLayerMap.insert(FontLayerMap::value_type("", aFontLayer)).first;

	aFontLayer->mImage = (MemoryImage*)theFontImage;
	aFontLayer->mDefaultHeight = aFontLayer->mImage->GetHeight();
	aFontLayer->mAscent = aFontLayer->mImage->GetHeight();
}

ImageFont::ImageFont(const ImageFont& theImageFont) :
	_Font(theImageFont),
	mFontData(theImageFont.mFontData),
	mPointSize(theImageFont.mPointSize),
	mTagVector(theImageFont.mTagVector),
	mActiveListValid(theImageFont.mActiveListValid),
	mActiveLayerList(theImageFont.mActiveLayerList),
	mScale(theImageFont.mScale),
	mForceScaledImagesWhite(theImageFont.mForceScaledImagesWhite)
{
	mFontData->Ref();
}

ImageFont::ImageFont(Image* theFontImage, const std::string& theFontDescFileName)
{

	mScale = 1.0;
	mFontData = new FontData();
	mFontData->Ref();
	mFontData->LoadLegacy(theFontImage, theFontDescFileName);
	mPointSize = mFontData->mDefaultPointSize;
	GenerateActiveFontLayers();
	mActiveListValid = true;
}

ImageFont::~ImageFont()
{
	mFontData->DeRef();
}

void ImageFont::GenerateActiveFontLayers()
{
	if (!mFontData->mInitialized)
		return;

	mActiveLayerList.clear();

	uint32_t i;

	mAscent = 0;
	mAscentPadding = 0;
	mHeight = 0;
	mLineSpacingOffset = 0;

	FontLayerList::iterator anItr = mFontData->mFontLayerList.begin();

	bool firstLayer = true;

	while (anItr != mFontData->mFontLayerList.end())
	{
		FontLayer* aFontLayer = &*anItr;

		if ((mPointSize >= aFontLayer->mMinPointSize) &&
			((mPointSize <= aFontLayer->mMaxPointSize) || (aFontLayer->mMaxPointSize == -1)))
		{
			bool active = true;

			// Make sure all required tags are included
			for (i = 0; i < aFontLayer->mRequiredTags.size(); i++)
				if (std::find(mTagVector.begin(), mTagVector.end(), aFontLayer->mRequiredTags[i]) == mTagVector.end())
					active = false;

			// Make sure no excluded tags are included
			for (i = 0; i < mTagVector.size(); i++)
				if (std::find(aFontLayer->mExcludedTags.begin(), aFontLayer->mExcludedTags.end(),
					mTagVector[i]) != aFontLayer->mExcludedTags.end())
					active = false;

			if (active)
			{
				mActiveLayerList.push_back(ActiveFontLayer());

				ActiveFontLayer* anActiveFontLayer = &mActiveLayerList.back();

				anActiveFontLayer->mBaseFontLayer = aFontLayer;

				double aLayerPointSize = 1;
				double aPointSize = mScale;

				if ((mScale == 1.0) && ((aFontLayer->mPointSize == 0) || (mPointSize == aFontLayer->mPointSize)))
				{
					anActiveFontLayer->mScaledImage = aFontLayer->mImage;

					for (auto anItr = aFontLayer->mCharDataMap.begin(); anItr != aFontLayer->mCharDataMap.end(); anItr++)
					{
						anActiveFontLayer->mScaledCharImageRects.insert(CharRectMap::value_type(anItr->first, anItr->second.mImageRect));
					}
				}
				else
				{
					if (aFontLayer->mPointSize != 0)
					{
						aLayerPointSize = aFontLayer->mPointSize;
						aPointSize = mPointSize * mScale;
					}

					// Resize font elements
					anActiveFontLayer->mOwnedScaledImage = std::make_unique<MemoryImage>(mFontData->mApp);
					MemoryImage* aMemoryImage = (MemoryImage*)anActiveFontLayer->mOwnedScaledImage.get();

					int aCurX = 0;
					int aMaxHeight = 0;

					for (auto anItr = aFontLayer->mCharDataMap.begin(); anItr != aFontLayer->mCharDataMap.end(); anItr++)
					{
						Rect* anOrigRect = &anItr->second.mImageRect;

						Rect aScaledRect(aCurX, 0,
							(int)((anOrigRect->mWidth * aPointSize) / aLayerPointSize),
							(int)((anOrigRect->mHeight * aPointSize) / aLayerPointSize));

						anActiveFontLayer->mScaledCharImageRects[anItr->first] = aScaledRect;

						aMaxHeight = std::max(aMaxHeight, aScaledRect.mHeight);

						aCurX += aScaledRect.mWidth;
					}

					anActiveFontLayer->mScaledImage = aMemoryImage;

					// Create the image now
					aMemoryImage->Create(aCurX, aMaxHeight);

					Graphics g(aMemoryImage);

					for (auto anItr = aFontLayer->mCharDataMap.begin(); anItr != aFontLayer->mCharDataMap.end(); anItr++)
					{
						if ((Image*)aFontLayer->mImage != nullptr)
						{
							g.DrawImage(aFontLayer->mImage, anActiveFontLayer->mScaledCharImageRects[anItr->first], anItr->second.mImageRect);
						}
					}


					if (mForceScaledImagesWhite)
					{
						int aCount = aMemoryImage->mWidth * aMemoryImage->mHeight;
						uint32_t* aBits = aMemoryImage->GetBits();

						for (int i = 0; i < aCount; i++) {
							*(aBits) = *aBits | 0x00FFFFFF;
							aBits++;
						}
					}

					aMemoryImage->Palletize();
				}

				int aLayerAscent = (aFontLayer->mAscent * aPointSize) / aLayerPointSize;
				mAscent = std::max(mAscent, aLayerAscent);

				if (aFontLayer->mHeight != 0)
				{
					int aLayerHeight = (aFontLayer->mHeight * aPointSize) / aLayerPointSize;
					mHeight = std::max(mHeight, aLayerHeight);
				}
				else
				{
					int aLayerHeight = (aFontLayer->mDefaultHeight * aPointSize) / aLayerPointSize;
					mHeight = std::max(mHeight, aLayerHeight);
				}

				int anAscentPadding = (aFontLayer->mAscentPadding * aPointSize) / aLayerPointSize;
				if ((firstLayer) || (anAscentPadding < mAscentPadding))
					mAscentPadding = anAscentPadding;

				int aLineSpacingOffset = (aFontLayer->mLineSpacingOffset * aPointSize) / aLayerPointSize;
				if ((firstLayer) || (aLineSpacingOffset > mLineSpacingOffset))
					mLineSpacingOffset = aLineSpacingOffset;

				firstLayer = false;
			}
		}

		anItr++;
	}
}

int ImageFont::StringWidth(std::string_view theString)
{
	int aWidth = 0;
	char32_t aPrevChar = 0;
	size_t aOffset = 0;
	char32_t aChar = 0;
	while (UTF8DecodeNext(theString, aOffset, aChar))
	{
		aWidth += CharWidthKern(aChar, aPrevChar);
		aPrevChar = aChar;
	}

	return aWidth;
}

int ImageFont::CharWidthKern(char32_t theChar, char32_t thePrevChar)
{
	Prepare();

	int aMaxXPos = 0;
	double aPointSize = mPointSize * mScale;

	theChar = GetMappedChar(theChar);
	if (thePrevChar != 0)
		thePrevChar = GetMappedChar(thePrevChar);

	ActiveFontLayerList::iterator anItr = mActiveLayerList.begin();
	while (anItr != mActiveLayerList.end())
	{
		ActiveFontLayer* anActiveFontLayer = &*anItr;

		int aLayerXPos = 0;

		int aCharWidth;
		int aSpacing;

		int aLayerPointSize = anActiveFontLayer->mBaseFontLayer->mPointSize;

		CharData* aCharData = anActiveFontLayer->mBaseFontLayer->GetCharData(theChar);
		CharData* aPrevCharData = thePrevChar != 0 ? anActiveFontLayer->mBaseFontLayer->GetCharData(thePrevChar) : nullptr;

		if (aLayerPointSize == 0)
		{
			aCharWidth = aCharData->mWidth * mScale;

			if (thePrevChar != 0)
			{
				aSpacing = (anActiveFontLayer->mBaseFontLayer->mSpacing +
					aPrevCharData->mKerningOffsets[theChar]) * mScale;
			}
			else
				aSpacing = 0;
		}
		else
		{
			aCharWidth = (aCharData->mWidth * aPointSize / aLayerPointSize);

			if (thePrevChar != 0)
			{
				aSpacing = (anActiveFontLayer->mBaseFontLayer->mSpacing +
					aPrevCharData->mKerningOffsets[theChar]) * aPointSize / aLayerPointSize;
			}
			else
				aSpacing = 0;
		}

		aLayerXPos += aCharWidth + aSpacing;

		aMaxXPos = std::max(aMaxXPos, aLayerXPos);

		anItr++;
	}

	return aMaxXPos;
}

int ImageFont::CharWidth(char32_t theChar)
{
	return CharWidthKern(theChar, 0);
}

std::mutex gRenderCritSec;

#ifdef _WIN32
namespace
{
constexpr int kVectorFontSuperSample = 3;

struct WinGlyphKey
{
	char32_t ch;
	int pixelHeight;
	bool bold;
	bool outline;

	bool operator==(const WinGlyphKey& o) const = default;
};

struct WinGlyphKeyHash
{
	size_t operator()(const WinGlyphKey& k) const noexcept
	{
		return (static_cast<size_t>(k.ch) * 1315423911u) ^
			(static_cast<size_t>(k.pixelHeight) << 3) ^
			(static_cast<size_t>(k.bold) << 1) ^
			static_cast<size_t>(k.outline);
	}
};

struct WinCachedGlyph
{
	std::unique_ptr<MemoryImage> image;
	float logicalW = 0.0f;
	float logicalH = 0.0f;
	float offsetX = 0.0f;
	float offsetY = 0.0f; // offset from baseline (negative = above baseline)
	float advance = 0.0f;
	bool empty = true;
};

class WinVectorFontCache
{
public:
	WinVectorFontCache()
	{
		mDC = CreateCompatibleDC(nullptr);
		SetBkMode(mDC, TRANSPARENT);
		SetTextColor(mDC, RGB(255, 255, 255));
		const std::string fontPath = GetResourcePath("ui/pvz-cartoon.ttf");
		if (Sexy::FileExists(fontPath))
		{
			const int wideLen = MultiByteToWideChar(CP_UTF8, 0, fontPath.c_str(), -1, nullptr, 0);
			if (wideLen > 1)
			{
				mPrivateFontPath.resize(static_cast<size_t>(wideLen - 1));
				MultiByteToWideChar(CP_UTF8, 0, fontPath.c_str(), -1, mPrivateFontPath.data(), wideLen);
				if (AddFontResourceExW(mPrivateFontPath.c_str(), FR_PRIVATE, nullptr) > 0)
					mLoadedPrivateFont = true;
			}
		}
	}

	void ClearGlyphs()
	{
		mGlyphs.clear();
	}

	~WinVectorFontCache()
	{
		if (gSexyAppBase == nullptr)
		{
			for (auto& [k, g] : mGlyphs)
				g.image.release();
		}
		mGlyphs.clear();
		for (auto& [k, f] : mFonts)
			if (f) DeleteObject(f);
		if (mBitmap) DeleteObject(mBitmap);
		if (mDC) DeleteDC(mDC);
		if (mLoadedPrivateFont && !mPrivateFontPath.empty())
			RemoveFontResourceExW(mPrivateFontPath.c_str(), FR_PRIVATE, nullptr);
	}

	const WinCachedGlyph* GetGlyph(char32_t ch, int logicalPixelHeight, bool bold, bool outline)
	{
		if (ch <= 0x20 || ch > 0xFFFF)
			return nullptr;

		const WinGlyphKey key{ ch, logicalPixelHeight, bold, outline };
		if (auto it = mGlyphs.find(key); it != mGlyphs.end())
			return &it->second;

		HFONT hFont = GetFont(logicalPixelHeight * kVectorFontSuperSample, bold);
		if (!hFont)
			return nullptr;

		HGDIOBJ oldFont = SelectObject(mDC, hFont);
		TEXTMETRICW tm{};
		GetTextMetricsW(mDC, &tm);
		wchar_t wc = static_cast<wchar_t>(ch);
		SIZE sz{};
		GetTextExtentPoint32W(mDC, &wc, 1, &sz);

		const int pad = 6 * kVectorFontSuperSample;
		const int surfW = std::max(16, static_cast<int>(sz.cx) + pad * 2);
		const int surfH = std::max(16, static_cast<int>(tm.tmHeight) + pad * 2);
		EnsureSurface(surfW, surfH);

		// Clear working region to black
		for (int y = 0; y < surfH; ++y)
			std::memset(mBits + y * mSurfW, 0, static_cast<size_t>(surfW) * sizeof(uint32_t));

		TextOutW(mDC, pad, pad, &wc, 1);
		GdiFlush();
		SelectObject(mDC, oldFont);

		// Extract alpha channel
		std::vector<uint8_t> alpha(static_cast<size_t>(surfW) * surfH, 0);
		int minX = surfW, minY = surfH, maxX = -1, maxY = -1;
		for (int y = 0; y < surfH; ++y)
		{
			const uint32_t* row = mBits + y * mSurfW;
			for (int x = 0; x < surfW; ++x)
			{
				const uint32_t p = row[x];
				const uint8_t r = static_cast<uint8_t>((p >> 16) & 0xFF);
				const uint8_t g = static_cast<uint8_t>((p >> 8) & 0xFF);
				const uint8_t b = static_cast<uint8_t>(p & 0xFF);
				const uint8_t a = std::max({ r, g, b });
				if (a > 0)
				{
					alpha[static_cast<size_t>(y) * surfW + x] = a;
					if (x < minX) minX = x;
					if (y < minY) minY = y;
					if (x > maxX) maxX = x;
					if (y > maxY) maxY = y;
				}
			}
		}

		WinCachedGlyph glyph;
		glyph.advance = static_cast<float>(sz.cx) / kVectorFontSuperSample;

		if (maxX >= minX && maxY >= minY)
		{
			if (outline)
			{
				const int radius = kVectorFontSuperSample;
				const int oMinX = std::max(0, minX - radius);
				const int oMinY = std::max(0, minY - radius);
				const int oMaxX = std::min(surfW - 1, maxX + radius);
				const int oMaxY = std::min(surfH - 1, maxY + radius);
				std::vector<uint8_t> dilated(static_cast<size_t>(surfW) * surfH, 0);
				for (int y = oMinY; y <= oMaxY; ++y)
				{
					for (int x = oMinX; x <= oMaxX; ++x)
					{
						uint8_t best = 0;
						for (int dy = -radius; dy <= radius; ++dy)
						{
							const int sy = y + dy;
							if (sy < 0 || sy >= surfH) continue;
							for (int dx = -radius; dx <= radius; ++dx)
							{
								if (dx * dx + dy * dy > radius * radius + 1) continue;
								const int sx = x + dx;
								if (sx < 0 || sx >= surfW) continue;
								best = std::max(best, alpha[static_cast<size_t>(sy) * surfW + sx]);
							}
						}
						dilated[static_cast<size_t>(y) * surfW + x] = best;
					}
				}
				alpha.swap(dilated);
				minX = oMinX; minY = oMinY; maxX = oMaxX; maxY = oMaxY;
			}

			// 1px transparent border around cropped glyph for clean linear filtering
			const int cropW = (maxX - minX + 1) + 2;
			const int cropH = (maxY - minY + 1) + 2;
			auto img = std::make_unique<MemoryImage>(gSexyAppBase);
			img->Create(cropW, cropH);
			img->mHasAlpha = true;
			img->mHasTrans = true;
			img->mRenderFlags |= RenderImageFlag_UseA8R8G8B8;
			uint32_t* dst = img->GetBits();
			std::memset(dst, 0, static_cast<size_t>(cropW) * cropH * sizeof(uint32_t));
			for (int y = minY; y <= maxY; ++y)
			{
				const int dy = (y - minY) + 1;
				for (int x = minX; x <= maxX; ++x)
				{
					const uint8_t a = alpha[static_cast<size_t>(y) * surfW + x];
					if (a > 0)
						dst[dy * cropW + (x - minX + 1)] = (static_cast<uint32_t>(a) << 24) | 0x00FFFFFFu;
				}
			}
			img->BitsChanged();

			glyph.image = std::move(img);
			glyph.logicalW = static_cast<float>(cropW) / kVectorFontSuperSample;
			glyph.logicalH = static_cast<float>(cropH) / kVectorFontSuperSample;
			glyph.offsetX = static_cast<float>(minX - 1 - pad) / kVectorFontSuperSample;
			glyph.offsetY = static_cast<float>(minY - 1 - pad - tm.tmAscent) / kVectorFontSuperSample;
			glyph.empty = false;
		}

		auto [it, _] = mGlyphs.emplace(key, std::move(glyph));
		return &it->second;
	}

private:
	HFONT GetFont(int pixelHeight, bool bold)
	{
		const int key = (pixelHeight << 1) | (bold ? 1 : 0);
		if (auto it = mFonts.find(key); it != mFonts.end())
			return it->second;

		const wchar_t* faceName = mLoadedPrivateFont ? L"ZCOOL KuaiLe" : L"YouYuan";
		HFONT f = CreateFontW(
			-pixelHeight, 0, 0, 0,
			bold ? FW_BOLD : FW_NORMAL,
			FALSE, FALSE, FALSE,
			DEFAULT_CHARSET,
			OUT_TT_PRECIS,
			CLIP_DEFAULT_PRECIS,
			ANTIALIASED_QUALITY,
			DEFAULT_PITCH | FF_DONTCARE,
			faceName
		);
		mFonts.emplace(key, f);
		return f;
	}

	void EnsureSurface(int w, int h)
	{
		if (mBitmap && w <= mSurfW && h <= mSurfH)
			return;
		if (mBitmap)
		{
			DeleteObject(mBitmap);
			mBitmap = nullptr;
			mBits = nullptr;
		}
		mSurfW = std::max(w, 256);
		mSurfH = std::max(h, 256);
		BITMAPINFO bmi{};
		bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
		bmi.bmiHeader.biWidth = mSurfW;
		bmi.bmiHeader.biHeight = -mSurfH; // top-down
		bmi.bmiHeader.biPlanes = 1;
		bmi.bmiHeader.biBitCount = 32;
		bmi.bmiHeader.biCompression = BI_RGB;
		void* rawBits = nullptr;
		mBitmap = CreateDIBSection(mDC, &bmi, DIB_RGB_COLORS, &rawBits, nullptr, 0);
		mBits = static_cast<uint32_t*>(rawBits);
		SelectObject(mDC, mBitmap);
	}

	HDC mDC = nullptr;
	HBITMAP mBitmap = nullptr;
	uint32_t* mBits = nullptr;
	int mSurfW = 0;
	int mSurfH = 0;
	std::wstring mPrivateFontPath;
	bool mLoadedPrivateFont = false;
	std::unordered_map<int, HFONT> mFonts;
	std::unordered_map<WinGlyphKey, WinCachedGlyph, WinGlyphKeyHash> mGlyphs;
};

WinVectorFontCache& GetWinVectorFontCache()
{
	static WinVectorFontCache sCache;
	return sCache;
}
}

void Sexy::ClearWinVectorFontCache()
{
	std::scoped_lock anAutoCrit(gRenderCritSec);
	GetWinVectorFontCache().ClearGlyphs();
}

namespace
{

bool ContainsCaseInsensitive(std::string_view haystack, std::string_view needle)
{
	if (needle.empty() || haystack.size() < needle.size())
		return false;
	for (size_t i = 0; i + needle.size() <= haystack.size(); ++i)
	{
		bool match = true;
		for (size_t j = 0; j < needle.size(); ++j)
		{
			if (std::tolower(static_cast<unsigned char>(haystack[i + j])) !=
				std::tolower(static_cast<unsigned char>(needle[j])))
			{
				match = false;
				break;
			}
		}
		if (match)
			return true;
	}
	return false;
}
}

bool ImageFont::DrawStringMatrixWinVector(Graphics* g, const SexyMatrix3& theMatrix, std::string_view theString, const Color& theColor)
{
	std::scoped_lock anAutoCrit(gRenderCritSec);

	if (!mFontData->mInitialized || mScale != 1.0 || theString.empty() ||
		!g || !g->mDestImage || !GLImage::Check3D(g->mDestImage))
		return false;

	Prepare();

	const std::string& src = mFontData->mSourceFile;
	const bool isOutline = ContainsCaseInsensitive(src, "outline");
	const bool isBrightGreen = ContainsCaseInsensitive(src, "brightgreeninset");
	const bool isGreenInset = !isBrightGreen && ContainsCaseInsensitive(src, "greeninset");
	const bool isYellow = ContainsCaseInsensitive(src, "yellow");
	const bool isBlack = ContainsCaseInsensitive(src, "32black");
	const bool isDisplayFont = ContainsCaseInsensitive(src, "dwarven") ||
		ContainsCaseInsensitive(src, "houseofterror") ||
		ContainsCaseInsensitive(src, "continuum");
	const bool wantBold = isDisplayFont || isYellow || isGreenInset || isBrightGreen;
	const bool wantShadow = !isOutline && !isBlack &&
		(isYellow || isGreenInset || isBrightGreen ||
		 ContainsCaseInsensitive(src, "houseofterror") ||
		 ContainsCaseInsensitive(src, "dwarven"));

	int logicalPx = mPointSize > 0 ? mPointSize : mHeight;
	if (logicalPx <= 0)
		logicalPx = 16;
	logicalPx = std::clamp(static_cast<int>(std::lround(logicalPx * 1.02)), 11, 50);

	Color baseTint = theColor;
	if (isBrightGreen)
	{
		baseTint = Color(
			theColor.mRed * 32 / 255,
			theColor.mGreen * 238 / 255,
			theColor.mBlue * 32 / 255,
			theColor.mAlpha);
	}
	else if (isGreenInset)
	{
		baseTint = Color(
			theColor.mRed * 0 / 255,
			theColor.mGreen * 196 / 255,
			theColor.mBlue * 0 / 255,
			theColor.mAlpha);
	}
	else if (isYellow)
	{
		baseTint = Color(
			theColor.mRed * 255 / 255,
			theColor.mGreen * 232 / 255,
			theColor.mBlue * 80 / 255,
			theColor.mAlpha);
	}
	else if (isBlack)
	{
		baseTint = Color(0, 0, 0, theColor.mAlpha);
	}

	GLInterface* gl = static_cast<GLImage*>(g->mDestImage)->mGLInterface;
	WinVectorFontCache& cache = GetWinVectorFontCache();

	int aCurXPos = 0;
	size_t aDecodeOffset = 0;
	char32_t aPrevRawChar = 0;
	char32_t aCurRawChar = 0;
	while (UTF8DecodeNext(theString, aDecodeOffset, aCurRawChar))
	{
		char32_t aChar = GetMappedChar(aCurRawChar);
		int aCharAdvance = CharWidthKern(aCurRawChar, aPrevRawChar);
		int aCharBoxW = CharWidth(aCurRawChar);
		if (aCharAdvance <= 0)
			aCharAdvance = aCharBoxW;

		if (const WinCachedGlyph* glyph = cache.GetGlyph(aChar, logicalPx, wantBold, isOutline))
		{
			if (!glyph->empty && glyph->image)
			{
				const float centerBias = (aCharBoxW > 0 && glyph->advance > 0.0f)
					? (static_cast<float>(aCharBoxW) - glyph->advance) * 0.5f
					: 0.0f;
				const float localX = static_cast<float>(aCurXPos) + centerBias + glyph->offsetX;
				const float localY = glyph->offsetY;
				const Rect srcRect(0, 0, glyph->image->GetWidth(), glyph->image->GetHeight());

				SexyTransform2D scaleT;
				scaleT.Scale(glyph->logicalW / srcRect.mWidth, glyph->logicalH / srcRect.mHeight);

				if (wantShadow && baseTint.mAlpha > 0)
				{
					SexyTransform2D st = scaleT;
					st.Translate(localX + 1.0f, localY + 1.0f);
					SexyMatrix3 finalS = theMatrix * st;
					Color shadowColor(0, 0, 0, static_cast<int>(baseTint.mAlpha * 0.65f));
					gl->BltTransformed(glyph->image.get(), &g->mClipRect, shadowColor, g->mDrawMode, srcRect, finalS, true);
				}

				SexyTransform2D lt = scaleT;
				lt.Translate(localX, localY);
				SexyMatrix3 finalT = theMatrix * lt;
				gl->BltTransformed(glyph->image.get(), &g->mClipRect, baseTint, g->mDrawMode, srcRect, finalT, true);
			}
		}

		aCurXPos += aCharAdvance;
		aPrevRawChar = aCurRawChar;
	}
	return true;
}
#endif
static const int POOL_SIZE = 4096;
static RenderCommand gRenderCommandPool[POOL_SIZE];
static RenderCommand* gRenderTail[256];
static RenderCommand* gRenderHead[256];

void ImageFont::DrawStringEx(Graphics* g, int theX, int theY, std::string_view theString, const Color& theColor, RectList* theDrawnAreas, int* theWidth)
{
	std::scoped_lock anAutoCrit(gRenderCritSec);

	int aPoolIdx;

	for (aPoolIdx = 0; aPoolIdx < 256; aPoolIdx++)
	{
		gRenderHead[aPoolIdx] = nullptr;
		gRenderTail[aPoolIdx] = nullptr;
	}

	if (theDrawnAreas != nullptr)
		theDrawnAreas->clear();

	if (!mFontData->mInitialized)
	{
		if (theWidth != nullptr)
			*theWidth = 0;
		return;
	}

	Prepare();

#ifdef _WIN32
	if (theDrawnAreas == nullptr && mScale == 1.0 && !theString.empty() &&
		g && g->mDestImage && GLImage::Check3D(g->mDestImage))
	{
		const std::string& src = mFontData->mSourceFile;
		const bool isOutline = ContainsCaseInsensitive(src, "outline");
		const bool isBrightGreen = ContainsCaseInsensitive(src, "brightgreeninset");
		const bool isGreenInset = !isBrightGreen && ContainsCaseInsensitive(src, "greeninset");
		const bool isYellow = ContainsCaseInsensitive(src, "yellow");
		const bool isBlack = ContainsCaseInsensitive(src, "32black");
		const bool isDisplayFont = ContainsCaseInsensitive(src, "dwarven") ||
			ContainsCaseInsensitive(src, "houseofterror") ||
			ContainsCaseInsensitive(src, "continuum");
		const bool wantBold = isDisplayFont || isYellow || isGreenInset || isBrightGreen;
		const bool wantShadow = !isOutline && !isBlack &&
			(isYellow || isGreenInset || isBrightGreen ||
			 ContainsCaseInsensitive(src, "houseofterror") ||
			 ContainsCaseInsensitive(src, "dwarven"));

		int logicalPx = mPointSize > 0 ? mPointSize : mHeight;
		if (logicalPx <= 0)
			logicalPx = 16;
		logicalPx = std::clamp(static_cast<int>(std::lround(logicalPx * 1.02)), 11, 50);

		Color baseTint = theColor;
		if (isBrightGreen)
		{
			baseTint = Color(
				theColor.mRed * 32 / 255,
				theColor.mGreen * 238 / 255,
				theColor.mBlue * 32 / 255,
				theColor.mAlpha);
		}
		else if (isGreenInset)
		{
			baseTint = Color(
				theColor.mRed * 0 / 255,
				theColor.mGreen * 196 / 255,
				theColor.mBlue * 0 / 255,
				theColor.mAlpha);
		}
		else if (isYellow)
		{
			baseTint = Color(
				theColor.mRed * 255 / 255,
				theColor.mGreen * 232 / 255,
				theColor.mBlue * 80 / 255,
				theColor.mAlpha);
		}
		else if (isBlack)
		{
			baseTint = Color(0, 0, 0, theColor.mAlpha);
		}

		GLInterface* gl = static_cast<GLImage*>(g->mDestImage)->mGLInterface;
		WinVectorFontCache& cache = GetWinVectorFontCache();

		int aCurXPos = theX;
		size_t aDecodeOffset = 0;
		char32_t aPrevRawChar = 0;
		char32_t aCurRawChar = 0;
		while (UTF8DecodeNext(theString, aDecodeOffset, aCurRawChar))
		{
			char32_t aChar = GetMappedChar(aCurRawChar);

			// Keep exact original ImageFont advance width so all wrapping/centering/buttons stay pixel-accurate.
			int aCharAdvance = CharWidthKern(aCurRawChar, aPrevRawChar);
			int aCharBoxW = CharWidth(aCurRawChar);
			if (aCharAdvance <= 0)
				aCharAdvance = aCharBoxW;

			if (const WinCachedGlyph* glyph = cache.GetGlyph(aChar, logicalPx, wantBold, isOutline))
			{
				if (!glyph->empty && glyph->image)
				{
					const float centerBias = (aCharBoxW > 0 && glyph->advance > 0.0f)
						? (static_cast<float>(aCharBoxW) - glyph->advance) * 0.5f
						: 0.0f;
					float drawX = static_cast<float>(aCurXPos) + centerBias + glyph->offsetX + g->mTransX;
					float drawY = static_cast<float>(theY) + glyph->offsetY + g->mTransY;
					float drawW = glyph->logicalW;
					float drawH = glyph->logicalH;

					if (g->mScaleX != 1.0f || g->mScaleY != 1.0f)
					{
						drawX = g->mScaleOrigX + (drawX - g->mScaleOrigX) * g->mScaleX;
						drawY = g->mScaleOrigY + (drawY - g->mScaleOrigY) * g->mScaleY;
						drawW *= g->mScaleX;
						drawH *= g->mScaleY;
					}

					const Rect srcRect(0, 0, glyph->image->GetWidth(), glyph->image->GetHeight());
					SexyTransform2D t;
					t.Scale(drawW / srcRect.mWidth, drawH / srcRect.mHeight);

					if (wantShadow && baseTint.mAlpha > 0)
					{
						SexyTransform2D st = t;
						st.Translate(drawX + 1.0f, drawY + 1.0f);
						Color shadowColor(0, 0, 0, static_cast<int>(baseTint.mAlpha * 0.65f));
						gl->BltTransformed(glyph->image.get(), &g->mClipRect, shadowColor, g->mDrawMode, srcRect, st, true);
					}

					t.Translate(drawX, drawY);
					gl->BltTransformed(glyph->image.get(), &g->mClipRect, baseTint, g->mDrawMode, srcRect, t, true);
				}
			}

			aCurXPos += aCharAdvance;
			aPrevRawChar = aCurRawChar;
		}

		if (theWidth != nullptr)
			*theWidth = aCurXPos - theX;
		return;
	}
#endif

	bool colorizeImages = g->GetColorizeImages();
	g->SetColorizeImages(true);

	int aCurXPos = theX;
	int aCurPoolIdx = 0;

	size_t aDecodeOffset = 0;
	char32_t aCurRawChar = 0;
	char32_t aNextRawChar = 0;

	bool aHasCur = UTF8DecodeNext(theString, aDecodeOffset, aCurRawChar);

	while (aHasCur)
	{
		bool aHasNext = UTF8DecodeNext(theString, aDecodeOffset, aNextRawChar);

		char32_t aChar = GetMappedChar(aCurRawChar);

		char32_t aNextChar = aHasNext ? GetMappedChar(aNextRawChar) : 0;

		int aMaxXPos = aCurXPos;

		ActiveFontLayerList::iterator anItr = mActiveLayerList.begin();
		int aLayerOrderOffset = 0; // To ensure the order of font rendering
		while (anItr != mActiveLayerList.end())
		{
			ActiveFontLayer* anActiveFontLayer = &*anItr;

			int aLayerXPos = aCurXPos;

			int anImageX;
			int anImageY;
			int aCharWidth;
			int aSpacing;

			int aLayerPointSize = anActiveFontLayer->mBaseFontLayer->mPointSize;

			double aScale = mScale;
			if (aLayerPointSize != 0)
				aScale *= (float)mPointSize / (float)aLayerPointSize;

			CharData* aCharData = anActiveFontLayer->mBaseFontLayer->GetCharData(aChar);

			if (aScale == 1.0)
			{
				anImageX = aLayerXPos + anActiveFontLayer->mBaseFontLayer->mOffset.mX + aCharData->mOffset.mX;
				anImageY = theY - (anActiveFontLayer->mBaseFontLayer->mAscent - anActiveFontLayer->mBaseFontLayer->mOffset.mY - aCharData->mOffset.mY);
				aCharWidth = aCharData->mWidth;

				if (aNextChar != 0)
				{
					aSpacing = anActiveFontLayer->mBaseFontLayer->mSpacing +
						aCharData->mKerningOffsets[aNextChar];
				}
				else
					aSpacing = 0;
			}
			else
			{
				anImageX = aLayerXPos + (int)((anActiveFontLayer->mBaseFontLayer->mOffset.mX + aCharData->mOffset.mX) * aScale);
				anImageY = theY - (int)((anActiveFontLayer->mBaseFontLayer->mAscent - anActiveFontLayer->mBaseFontLayer->mOffset.mY - aCharData->mOffset.mY) * aScale);
				aCharWidth = (aCharData->mWidth * aScale);

				if (aNextChar != 0)
				{
					aSpacing = (int)((anActiveFontLayer->mBaseFontLayer->mSpacing +
						aCharData->mKerningOffsets[aNextChar]) * aScale);
				}
				else
					aSpacing = 0;
			}

			Color aColor;
			aColor.mRed = std::min((theColor.mRed * anActiveFontLayer->mBaseFontLayer->mColorMult.mRed / 255) + anActiveFontLayer->mBaseFontLayer->mColorAdd.mRed, 255);
			aColor.mGreen = std::min((theColor.mGreen * anActiveFontLayer->mBaseFontLayer->mColorMult.mGreen / 255) + anActiveFontLayer->mBaseFontLayer->mColorAdd.mGreen, 255);
			aColor.mBlue = std::min((theColor.mBlue * anActiveFontLayer->mBaseFontLayer->mColorMult.mBlue / 255) + anActiveFontLayer->mBaseFontLayer->mColorAdd.mBlue, 255);
			aColor.mAlpha = std::min((theColor.mAlpha * anActiveFontLayer->mBaseFontLayer->mColorMult.mAlpha / 255) + anActiveFontLayer->mBaseFontLayer->mColorAdd.mAlpha, 255);

			int anOrder = aLayerOrderOffset + anActiveFontLayer->mBaseFontLayer->mBaseOrder + aCharData->mOrder;

			if (aCurPoolIdx >= POOL_SIZE)
				break;

			Rect& aScaledCharRect = anActiveFontLayer->mScaledCharImageRects[aChar];

			RenderCommand* aRenderCommand = &gRenderCommandPool[aCurPoolIdx++];

			aRenderCommand->mImage = anActiveFontLayer->mScaledImage;
			aRenderCommand->mColor = aColor;
			aRenderCommand->mDest[0] = anImageX;
			aRenderCommand->mDest[1] = anImageY;
			aRenderCommand->mSrc[0] = aScaledCharRect.mX;
			aRenderCommand->mSrc[1] = aScaledCharRect.mY;
			aRenderCommand->mSrc[2] = aScaledCharRect.mWidth;
			aRenderCommand->mSrc[3] = aScaledCharRect.mHeight;
			aRenderCommand->mMode = anActiveFontLayer->mBaseFontLayer->mDrawMode;
			aRenderCommand->mNext = nullptr;

			int anOrderIdx = std::clamp(anOrder + 128, 0, 255);

			if (gRenderTail[anOrderIdx] == nullptr)
			{
				gRenderTail[anOrderIdx] = aRenderCommand;
				gRenderHead[anOrderIdx] = aRenderCommand;
			}
			else
			{
				gRenderTail[anOrderIdx]->mNext = aRenderCommand;
				gRenderTail[anOrderIdx] = aRenderCommand;
			}

			if (theDrawnAreas != nullptr)
			{
				Rect aDestRect(anImageX, anImageY, aScaledCharRect.mWidth, aScaledCharRect.mHeight);

				theDrawnAreas->push_back(aDestRect);

			}

			aLayerXPos += aCharWidth + aSpacing;

			aMaxXPos = std::max(aMaxXPos, aLayerXPos);

			anItr++;
			aLayerOrderOffset++;
		}

		aCurXPos = aMaxXPos;

		aCurRawChar = aNextRawChar;
		aHasCur = aHasNext;
	}

	if (theWidth != nullptr)
		*theWidth = aCurXPos - theX;

	Color anOrigColor = g->GetColor();

	for (aPoolIdx = 0; aPoolIdx < 256; aPoolIdx++)
	{
		RenderCommand* aRenderCommand = gRenderHead[aPoolIdx];

		while (aRenderCommand != nullptr)
		{
			int anOldDrawMode = g->GetDrawMode();
			if (aRenderCommand->mMode != -1)
				g->SetDrawMode(aRenderCommand->mMode);
			g->SetColor(Color(aRenderCommand->mColor));
			if (aRenderCommand->mImage != nullptr)
				g->DrawImage(aRenderCommand->mImage, aRenderCommand->mDest[0], aRenderCommand->mDest[1], Rect(aRenderCommand->mSrc[0], aRenderCommand->mSrc[1], aRenderCommand->mSrc[2], aRenderCommand->mSrc[3]));
			g->SetDrawMode(anOldDrawMode);

			aRenderCommand = aRenderCommand->mNext;
		}
	}

	g->SetColor(anOrigColor);

	g->SetColorizeImages(colorizeImages);
}

void ImageFont::DrawString(Graphics* g, int theX, int theY, std::string_view theString, const Color& theColor, [[maybe_unused]] const Rect& theClipRect)
{
	DrawStringEx(g, theX, theY, theString, theColor, nullptr, nullptr);
}

_Font* ImageFont::Duplicate()
{
	return new ImageFont(*this);
}

void ImageFont::SetPointSize(int thePointSize)
{
	mPointSize = thePointSize;
	mActiveListValid = false;
}

void ImageFont::SetScale(double theScale)
{
	mScale = theScale;
	mActiveListValid = false;
}

int	ImageFont::GetPointSize()
{
	return mPointSize;
}

int	ImageFont::GetDefaultPointSize()
{
	return mFontData->mDefaultPointSize;
}

bool ImageFont::AddTag(const std::string& theTagName)
{
	if (HasTag(theTagName))
		return false;

	std::string aTagName = StringToUpper(theTagName);
	mTagVector.push_back(aTagName);
	mActiveListValid = false;
	return true;
}

bool ImageFont::RemoveTag(const std::string& theTagName)
{
	std::string aTagName = StringToUpper(theTagName);

	std::vector<std::string>::iterator anItr = std::find(mTagVector.begin(), mTagVector.end(), aTagName);
	if (anItr == mTagVector.end())
		return false;

	mTagVector.erase(anItr);
	mActiveListValid = false;
	return true;
}

bool ImageFont::HasTag(const std::string& theTagName)
{
	std::vector<std::string>::iterator anItr = std::find(mTagVector.begin(), mTagVector.end(), theTagName);
	return anItr != mTagVector.end();
}

std::string ImageFont::GetDefine(const std::string& theName)
{
	DataElement* aDataElement = mFontData->Dereference(theName);

	if (aDataElement == nullptr)
		return "";

	return mFontData->DataElementToString(aDataElement);
}

void ImageFont::Prepare()
{
	if (!mActiveListValid)
	{
		GenerateActiveFontLayers();
		mActiveListValid = true;
	}
}

char32_t ImageFont::GetMappedChar(char32_t theChar)
{
	auto anItr = mFontData->mCharMap.find(theChar);
	if (anItr != mFontData->mCharMap.end())
	{
		return anItr->second;
	}
	return theChar;
}
