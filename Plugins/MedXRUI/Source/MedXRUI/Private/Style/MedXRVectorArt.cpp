#include "Style/MedXRVectorArt.h"

#include "MedXRUI.h"

namespace
{
	constexpr float DotThreshold = 0.05f;

	/** Cursor over SVG path data. */
	struct FPathReader
	{
		const TCHAR* S;
		int32 Len;
		int32 I = 0;

		explicit FPathReader(const FString& In) : S(*In), Len(In.Len()) {}

		void SkipSeparators()
		{
			while (I < Len && (FChar::IsWhitespace(S[I]) || S[I] == TEXT(',')))
			{
				++I;
			}
		}

		bool AtEnd() { SkipSeparators(); return I >= Len; }

		bool PeekIsNumber()
		{
			SkipSeparators();
			if (I >= Len) return false;
			const TCHAR C = S[I];
			return FChar::IsDigit(C) || C == TEXT('-') || C == TEXT('+') || C == TEXT('.');
		}

		bool ReadNumber(float& Out)
		{
			SkipSeparators();
			const int32 Start = I;
			if (I < Len && (S[I] == TEXT('-') || S[I] == TEXT('+'))) ++I;
			bool bDigits = false;
			while (I < Len && FChar::IsDigit(S[I])) { ++I; bDigits = true; }
			if (I < Len && S[I] == TEXT('.'))
			{
				++I;
				while (I < Len && FChar::IsDigit(S[I])) { ++I; bDigits = true; }
			}
			if (bDigits && I < Len && (S[I] == TEXT('e') || S[I] == TEXT('E')))
			{
				int32 J = I + 1;
				if (J < Len && (S[J] == TEXT('-') || S[J] == TEXT('+'))) ++J;
				if (J < Len && FChar::IsDigit(S[J]))
				{
					I = J;
					while (I < Len && FChar::IsDigit(S[I])) ++I;
				}
			}
			if (!bDigits)
			{
				I = Start;
				return false;
			}
			Out = FCString::Atof(*FString::ConstructFromPtrSize(S + Start, I - Start));
			return true;
		}

		/** Arc flags are a single 0/1 character and may be packed without separators. */
		bool ReadFlag(bool& Out)
		{
			SkipSeparators();
			if (I < Len && (S[I] == TEXT('0') || S[I] == TEXT('1')))
			{
				Out = S[I] == TEXT('1');
				++I;
				return true;
			}
			return false;
		}
	};

	/** SVG arc (endpoint parameterisation, spec F.6.5) appended as a polyline, excluding the start point. */
	void AppendArc(TArray<FVector2f>& Out, FVector2f P1, float Rx, float Ry, float PhiDeg, bool bLarge, bool bSweep, FVector2f P2)
	{
		if (P1.Equals(P2, 1e-5f))
		{
			return;
		}
		Rx = FMath::Abs(Rx);
		Ry = FMath::Abs(Ry);
		if (Rx < 1e-6f || Ry < 1e-6f)
		{
			Out.Add(P2);
			return;
		}
		const float Phi = FMath::DegreesToRadians(PhiDeg);
		const float CosPhi = FMath::Cos(Phi), SinPhi = FMath::Sin(Phi);
		const FVector2f D = (P1 - P2) * 0.5f;
		const float X1p = CosPhi * D.X + SinPhi * D.Y;
		const float Y1p = -SinPhi * D.X + CosPhi * D.Y;

		// Scale radii up if they cannot span the endpoints.
		const float Lambda = (X1p * X1p) / (Rx * Rx) + (Y1p * Y1p) / (Ry * Ry);
		if (Lambda > 1.f)
		{
			const float S = FMath::Sqrt(Lambda);
			Rx *= S;
			Ry *= S;
		}
		const float Num = Rx * Rx * Ry * Ry - Rx * Rx * Y1p * Y1p - Ry * Ry * X1p * X1p;
		const float Den = Rx * Rx * Y1p * Y1p + Ry * Ry * X1p * X1p;
		float Coef = Den > 0.f ? FMath::Sqrt(FMath::Max(0.f, Num / Den)) : 0.f;
		if (bLarge == bSweep)
		{
			Coef = -Coef;
		}
		const float Cxp = Coef * (Rx * Y1p / Ry);
		const float Cyp = Coef * -(Ry * X1p / Rx);
		const FVector2f Mid = (P1 + P2) * 0.5f;
		const FVector2f C(CosPhi * Cxp - SinPhi * Cyp + Mid.X, SinPhi * Cxp + CosPhi * Cyp + Mid.Y);

		auto Angle = [](float Ux, float Uy, float Vx, float Vy)
		{
			return FMath::Atan2(Ux * Vy - Uy * Vx, Ux * Vx + Uy * Vy);
		};
		const float Theta1 = Angle(1.f, 0.f, (X1p - Cxp) / Rx, (Y1p - Cyp) / Ry);
		float DTheta = Angle((X1p - Cxp) / Rx, (Y1p - Cyp) / Ry, (-X1p - Cxp) / Rx, (-Y1p - Cyp) / Ry);
		if (!bSweep && DTheta > 0.f) DTheta -= 2.f * PI;
		if (bSweep && DTheta < 0.f) DTheta += 2.f * PI;

		const int32 Segments = FMath::Max(4, FMath::CeilToInt(FMath::Abs(DTheta) / (PI / 16.f)));
		for (int32 K = 1; K <= Segments; ++K)
		{
			const float T = Theta1 + DTheta * (static_cast<float>(K) / Segments);
			const float Ex = Rx * FMath::Cos(T), Ey = Ry * FMath::Sin(T);
			Out.Add(FVector2f(CosPhi * Ex - SinPhi * Ey + C.X, SinPhi * Ex + CosPhi * Ey + C.Y));
		}
		Out.Last() = P2; // exact end point
	}

	float PolylineLength(const TArray<FVector2f>& P)
	{
		float L = 0.f;
		for (int32 K = 1; K < P.Num(); ++K)
		{
			L += FVector2f::Distance(P[K - 1], P[K]);
		}
		return L;
	}

	TArray<FVector2f> CirclePoints(const FVector2f& C, float R, int32 Segments = 48)
	{
		TArray<FVector2f> Out;
		Out.Reserve(Segments);
		for (int32 K = 0; K < Segments; ++K)
		{
			const float T = 2.f * PI * K / Segments;
			Out.Add(C + FVector2f(FMath::Cos(T), FMath::Sin(T)) * R);
		}
		return Out;
	}
}

// ---------------------------------------------------------------------------------------------------------------
bool MedXRVectorArt::ParsePath(const FString& D, TArray<TArray<FVector2f>>& OutSubpaths, TArray<bool>& OutClosed)
{
	OutSubpaths.Reset();
	OutClosed.Reset();
	FPathReader R(D);
	FVector2f Cur = FVector2f::ZeroVector;
	FVector2f Start = FVector2f::ZeroVector;
	TCHAR Cmd = 0;
	bool bOpen = false;

	auto Begin = [&](const FVector2f& P)
	{
		OutSubpaths.AddDefaulted_GetRef().Add(P);
		OutClosed.Add(false);
		Start = P;
		bOpen = true;
	};
	auto EnsureOpen = [&]()
	{
		if (!bOpen)
		{
			Begin(Cur);
		}
	};

	while (!R.AtEnd())
	{
		const TCHAR C = R.S[R.I];
		if (FChar::IsAlpha(C) && C != TEXT('e') && C != TEXT('E'))
		{
			Cmd = C;
			++R.I;
		}
		else if (!R.PeekIsNumber() || Cmd == 0)
		{
			return false;
		}

		const bool bRel = FChar::IsLower(Cmd);
		const FVector2f Base = bRel ? Cur : FVector2f::ZeroVector;
		switch (FChar::ToUpper(Cmd))
		{
		case TEXT('M'):
		{
			float X, Y;
			if (!R.ReadNumber(X) || !R.ReadNumber(Y)) return false;
			Cur = Base + FVector2f(X, Y);
			Begin(Cur);
			Cmd = bRel ? TEXT('l') : TEXT('L'); // subsequent pairs are implicit line-tos
			break;
		}
		case TEXT('L'):
		{
			float X, Y;
			if (!R.ReadNumber(X) || !R.ReadNumber(Y)) return false;
			EnsureOpen();
			Cur = Base + FVector2f(X, Y);
			OutSubpaths.Last().Add(Cur);
			break;
		}
		case TEXT('H'):
		{
			float X;
			if (!R.ReadNumber(X)) return false;
			EnsureOpen();
			Cur.X = bRel ? Cur.X + X : X;
			OutSubpaths.Last().Add(Cur);
			break;
		}
		case TEXT('V'):
		{
			float Y;
			if (!R.ReadNumber(Y)) return false;
			EnsureOpen();
			Cur.Y = bRel ? Cur.Y + Y : Y;
			OutSubpaths.Last().Add(Cur);
			break;
		}
		case TEXT('A'):
		{
			float Rx, Ry, Rot, X, Y;
			bool bLarge, bSweep;
			if (!R.ReadNumber(Rx) || !R.ReadNumber(Ry) || !R.ReadNumber(Rot) || !R.ReadFlag(bLarge) || !R.ReadFlag(bSweep)
				|| !R.ReadNumber(X) || !R.ReadNumber(Y))
			{
				return false;
			}
			EnsureOpen();
			const FVector2f End = Base + FVector2f(X, Y);
			AppendArc(OutSubpaths.Last(), Cur, Rx, Ry, Rot, bLarge, bSweep, End);
			Cur = End;
			break;
		}
		case TEXT('Z'):
			if (bOpen)
			{
				OutClosed.Last() = true;
			}
			Cur = Start;
			bOpen = false;
			Cmd = 0; // Z takes no arguments; numbers after it are an error
			break;
		default:
			return false; // curves are not used by the design system
		}
	}
	return true;
}

// ---------------------------------------------------------------------------------------------------------------
bool FMedXRVectorArt::AddPath(const FString& D, bool bFill, bool bAccent)
{
	TArray<TArray<FVector2f>> Subpaths;
	TArray<bool> Closed;
	if (!MedXRVectorArt::ParsePath(D, Subpaths, Closed))
	{
		UE_LOG(LogMedXRUI, Warning, TEXT("Vector art: could not parse path '%s'"), *D);
		return false;
	}
	for (int32 K = 0; K < Subpaths.Num(); ++K)
	{
		if (!bFill && PolylineLength(Subpaths[K]) < DotThreshold)
		{
			// Round cap of a zero-length segment: a dot of the stroke's diameter.
			FMedXRVectorElement& Dot = Elements.AddDefaulted_GetRef();
			Dot.Points = CirclePoints(Subpaths[K][0], StrokeWidth * 0.5f, 16);
			Dot.bFill = true;
			Dot.bClosed = true;
			Dot.bAccent = bAccent;
			continue;
		}
		FMedXRVectorElement& E = Elements.AddDefaulted_GetRef();
		E.Points = MoveTemp(Subpaths[K]);
		E.bFill = bFill;
		E.bClosed = Closed[K] || bFill;
		E.bAccent = bAccent;
	}
	return true;
}

void FMedXRVectorArt::AddCircle(const FVector2f& Center, float Radius, bool bFill, bool bAccent, float DashOn, float DashOff)
{
	FMedXRVectorElement& E = Elements.AddDefaulted_GetRef();
	E.Points = CirclePoints(Center, Radius);
	E.bFill = bFill;
	E.bClosed = true;
	E.bAccent = bAccent;
	E.DashOn = DashOn;
	E.DashOff = DashOff;
}

void FMedXRVectorArt::AddRoundRect(const FVector2f& Min, const FVector2f& Size, float Radius, bool bFill, bool bAccent)
{
	const float Rr = FMath::Clamp(Radius, 0.f, FMath::Min(Size.X, Size.Y) * 0.5f);
	const FVector2f Max = Min + Size;
	FMedXRVectorElement& E = Elements.AddDefaulted_GetRef();
	const FVector2f Centers[4] = {
		FVector2f(Max.X - Rr, Min.Y + Rr), FVector2f(Max.X - Rr, Max.Y - Rr),
		FVector2f(Min.X + Rr, Max.Y - Rr), FVector2f(Min.X + Rr, Min.Y + Rr) };
	constexpr int32 PerCorner = 8;
	for (int32 Corner = 0; Corner < 4; ++Corner)
	{
		const float A0 = -0.5f * PI + Corner * 0.5f * PI;
		for (int32 K = 0; K <= PerCorner; ++K)
		{
			const float T = A0 + 0.5f * PI * K / PerCorner;
			E.Points.Add(Centers[Corner] + FVector2f(FMath::Cos(T), FMath::Sin(T)) * Rr);
		}
	}
	E.bFill = bFill;
	E.bClosed = true;
	E.bAccent = bAccent;
}

// ---------------------------------------------------------------------------------------------------------------
namespace
{
	FMedXRVectorArt MakeIcon(EMedXRIcon Icon)
	{
		FMedXRVectorArt A;
		switch (Icon)
		{
		case EMedXRIcon::Check: A.AddPath(TEXT("M5 12.5l4.5 4.5L19 7.5")); break;
		case EMedXRIcon::Cross: A.AddPath(TEXT("M6 6l12 12M18 6L6 18")); break;
		case EMedXRIcon::Alert:
			A.AddPath(TEXT("M12 3.5L22 20.5H2z"));
			A.AddPath(TEXT("M12 10v4.5M12 17.5v.01"));
			break;
		case EMedXRIcon::AlertFilled:
			A.AddPath(TEXT("M12 3.5L22 20.5H2z"), true);
			A.AddPath(TEXT("M12 3.5L22 20.5H2z"));
			A.AddPath(TEXT("M12 10v4.5M12 17.5v.01"), false, true);
			break;
		case EMedXRIcon::Info:
			A.AddCircle(FVector2f(12.f, 12.f), 9.f);
			A.AddPath(TEXT("M12 11v5.5M12 7.5v.01"));
			break;
		case EMedXRIcon::Hand:
			A.AddPath(TEXT("M8 13V6.5a1.5 1.5 0 013 0V12m0-6.5a1.5 1.5 0 013 0V12m0-4.5a1.5 1.5 0 013 0V15a6 6 0 01-6 6h-.5a6 6 0 01-5-2.7L4 15.5a1.5 1.5 0 012.5-1.7L8 15.5"));
			break;
		case EMedXRIcon::Clock:
			A.AddCircle(FVector2f(12.f, 12.f), 9.f);
			A.AddPath(TEXT("M12 7v5l3 2"));
			break;
		case EMedXRIcon::Lock:
			A.AddRoundRect(FVector2f(5.f, 11.f), FVector2f(14.f, 10.f), 2.f, false);
			A.AddPath(TEXT("M8 11V8a4 4 0 018 0v3"));
			break;
		case EMedXRIcon::Play:
			A.AddPath(TEXT("M8 5.5v13l10.5-6.5z"), true);
			A.AddPath(TEXT("M8 5.5v13l10.5-6.5z"));
			break;
		case EMedXRIcon::Gear:
			A.AddCircle(FVector2f(12.f, 12.f), 3.f);
			A.AddPath(TEXT("M12 2.5v3M12 18.5v3M2.5 12h3M18.5 12h3M5.3 5.3l2.1 2.1M16.6 16.6l2.1 2.1M5.3 18.7l2.1-2.1M16.6 7.4l2.1-2.1"));
			break;
		case EMedXRIcon::User:
			A.AddCircle(FVector2f(12.f, 8.f), 4.f);
			A.AddPath(TEXT("M4 21a8 8 0 0116 0"));
			break;
		case EMedXRIcon::Target:
			A.AddCircle(FVector2f(12.f, 12.f), 8.f, false, false, 3.f, 3.f);
			A.AddCircle(FVector2f(12.f, 12.f), 2.f);
			break;
		case EMedXRIcon::Restart:
			A.AddPath(TEXT("M4 12A8 8 0 1 0 6.3 6.3L4 8.5"));
			A.AddPath(TEXT("M4 3.5V8.5H9"));
			break;
		case EMedXRIcon::Home:
			A.AddPath(TEXT("M3 11L12 3.5L21 11"));
			A.AddPath(TEXT("M5.5 9V20.5H18.5V9"));
			A.AddPath(TEXT("M10 20.5V14.5H14V20.5"));
			break;
		case EMedXRIcon::None:
			break;
		}
		return A;
	}

	FMedXRVectorArt MakeBone()
	{
		FMedXRVectorArt A;
		A.ViewMin = FVector2f(0.f, -2.f);
		A.ViewSize = FVector2f(220.f, 100.f);
		A.StrokeWidth = 10.f;
		A.AddRoundRect(FVector2f(40.f, 36.f), FVector2f(140.f, 24.f), 12.f);
		for (const FVector2f& C : { FVector2f(34.f, 30.f), FVector2f(34.f, 66.f), FVector2f(186.f, 30.f), FVector2f(186.f, 66.f) })
		{
			A.AddCircle(C, 18.f, true);
		}
		return A;
	}

	FMedXRVectorArt MakeVentTrace()
	{
		FMedXRVectorArt A;
		A.ViewSize = FVector2f(240.f, 100.f);
		A.StrokeWidth = 5.f;
		FMedXRVectorElement& E = A.Elements.AddDefaulted_GetRef();
		constexpr int32 N = 160;
		for (int32 K = 0; K <= N; ++K)
		{
			const float T = static_cast<float>(K) / N * 2.f;
			E.Points.Add(FVector2f(static_cast<float>(K) / N * 240.f,
				92.f - MedXRVectorArt::SampleBreath(false, T - FMath::FloorToFloat(T), 0.33f) * 84.f));
		}
		return A;
	}
}

const FMedXRVectorArt& MedXRVectorArt::Icon(EMedXRIcon InIcon)
{
	static TArray<FMedXRVectorArt> Cache = []()
	{
		TArray<FMedXRVectorArt> Out;
		for (int32 K = 0; K <= static_cast<int32>(EMedXRIcon::Home); ++K)
		{
			Out.Add(MakeIcon(static_cast<EMedXRIcon>(K)));
		}
		return Out;
	}();
	const int32 Index = static_cast<int32>(InIcon);
	return Cache.IsValidIndex(Index) ? Cache[Index] : Cache[0];
}

const FMedXRVectorArt& MedXRVectorArt::BoneShapes()
{
	static const FMedXRVectorArt Bone = MakeBone();
	return Bone;
}

const FMedXRVectorArt& MedXRVectorArt::ModuleArt(EMedXRModuleArt Art)
{
	static const FMedXRVectorArt Empty;
	static const FMedXRVectorArt Trace = MakeVentTrace();
	switch (Art)
	{
	case EMedXRModuleArt::Anatomy:    return BoneShapes();
	case EMedXRModuleArt::Ventilator: return Trace;
	default:                          return Empty;
	}
}

float MedXRVectorArt::SampleBreath(bool bFlow, float Phase, float InspFraction)
{
	const float Ti = FMath::Max(InspFraction, KINDA_SMALL_NUMBER);
	if (bFlow)
	{
		return Phase < Ti ? 0.9f - 0.6f * (Phase / Ti) : -0.95f * FMath::Exp(-(Phase - Ti) / 0.09f);
	}
	return Phase < Ti ? 0.2f + 0.75f * (1.f - FMath::Exp(-Phase / 0.04f)) : 0.2f + 0.75f * FMath::Exp(-(Phase - Ti) / 0.05f);
}
