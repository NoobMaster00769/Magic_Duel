#include "ArcaneWeaving.h"
#include "MageCharacter.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/PlayerController.h"

namespace
{
using V = FVector2D;
V At(const TArray<FIntPoint> &P, int i)
{
    return V(P[i].X, P[i].Y);
}
double Cross(V A, V B)
{
    return A.X * B.Y - A.Y * B.X;
}

// Sample at equal arc length, independent of event frequency and winding.
int Loop(const TArray<FIntPoint> &P, int Start, int &Stop, double &Width, const FWeaveRules &R)
{
    V A = At(P, Start);
    FBox2D Bounds(ForceInit);
    Bounds += A;
    double L = 0, Nearest = 1e9;
    Stop = -1;
    for (int i = Start + 1; i < P.Num(); i++)
    {
        V Q = At(P, i);
        Bounds += Q;
        L += (Q - At(P, i - 1)).Size();
        double D = (Q - A).Size(), W = Bounds.GetSize().GetMax();
        if (W < R.MinExtent || L < 1.96 * W)
            continue;
        if (D <= R.Closure * W && D < Nearest)
        {
            Nearest = D;
            Stop = i;
            Width = W;
        }
        if (Stop > 0 && (D > R.Closure * W || D > Nearest + .06 * W))
            break;
    }
    // Accept a short final side only when its tangent aims back at the origin.
    // Keep this fallback out of the continuous loop splitter.
    const bool Extended = Stop < 0;
    if (Extended && P.Num() >= Start + 4)
    {
        int Last = P.Num() - 1;
        V Gap = A - At(P, Last);
        double W = Bounds.GetSize().GetMax();
        int From = Last - 1;
        while (From > Start && (At(P, Last) - At(P, From)).Size() < .16 * W)
            --From;
        V Tangent = At(P, Last) - At(P, From);
        if (W >= R.MinExtent && Gap.Size() <= W * FMath::Min(.54f, 1.72f * R.Closure) &&
            V::DotProduct(Tangent.GetSafeNormal(), Gap.GetSafeNormal()) > .935)
        {
            Stop = Last;
            Width = W;
            Nearest = Gap.Size();
        }
    }
    if (Stop < Start + 3)
        return 0;
    Bounds.Init();
    TArray<double> Dist;
    Dist.Add(0);
    for (int i = Start; i <= Stop; i++)
    {
        Bounds += At(P, i);
        if (i > Start)
            Dist.Add(Dist.Last() + (At(P, i) - At(P, i - 1)).Size());
    }
    V S = Bounds.GetSize();
    if (S.GetMin() < FMath::Max(5., .39 * S.GetMax()))
        return 0;
    double Length = Dist.Last() + Nearest;
    if (Length < 2.08 * Width || Length > 4.7 * Width)
        return 0;
    V Samples[32];
    double Error[4] = {};
    double Area = 0;
    int k = 1;
    for (int i = 0; i < 32; i++)
    {
        double T = Length * i / 32;
        while (k < Dist.Num() && Dist[k] < T)
            ++k;
        V B = At(P, Start + k - 1), C = k == Dist.Num() ? A : At(P, Start + k);
        V Q = (B + (C - B).GetSafeNormal() * (T - Dist[k - 1]) - Bounds.GetCenter()) / S;
        Samples[i] = Q;
        double X = FMath::Abs(Q.X), Y = FMath::Abs(Q.Y);
        Error[0] += FMath::Abs(Q.Size() - .5);
        Error[2] += .5 - FMath::Max(X, Y);
        Error[3] += FMath::Abs(X + Y - .5) * .7071;
    }
    for (int i = 0; i < 32; i++)
        Area += Cross(Samples[i], Samples[(i + 1) % 32]);
    Area = FMath::Abs(Area) * .5;
    if (Area < .265 || Area > 1.01)
        return 0;
    // A triangle occupies nearly its whole maximum inscribed triangle, unlike a diamond.
    double Tri = 0;
    for (int a = 0; a < 30; a++)
        for (int b = a + 1; b < 31; b++)
            for (int c = b + 1; c < 32; c++)
                Tri = FMath::Max(Tri, FMath::Abs(Cross(Samples[b] - Samples[a], Samples[c] - Samples[a])) * .5);
    if (Area < .68 && Tri > Area * R.TriangleFit)
        return 2;
    int Best = Error[2] < Error[0] ? 2 : 0;
    if (Area < .69 && Error[3] < Error[Best] + 32 * R.DiamondBias)
        Best = 3;
    if (Extended && Best != 3)
        return 0;
    return Error[Best] / 32 <= R.FitTolerance ? 1 << Best : 0;
}
bool Valid(const TArray<FIntPoint> &P)
{
    if (P.IsEmpty() || P.Num() > 128 || P[0] != FIntPoint::ZeroValue)
        return false;
    for (auto Q : P)
        if (Q.X < -8192 || Q.X > 8192 || Q.Y < -8192 || Q.Y > 8192)
            return false;
    return true;
}
} // namespace
void Inscription::Parse(FInscriptionTrace &I, const FWeaveRules &R)
{
    const auto &P = I.Points;
    I.First = I.Schools = I.Split = I.Tail = 0;
    I.Finish = EFinish::None;
    if (!Valid(P))
        return;
    double W = 0;
    int End = 0;
    I.First = I.Schools = Loop(P, 0, End, W, R);
    if (!I.First)
        return;
    I.Split = I.Tail = End;
    double SecondSize = 0;
    int End2 = 0;
    int Second = Loop(P, End, End2, SecondSize, R);
    if (Second)
    {
        if (I.First == Second)
            return;
        I.Schools |= Second;
        I.Tail = End2;
        W = SecondSize;
    }
    V D = At(P, P.Num() - 1) - At(P, I.Tail);
    double L = D.Size(), Path = 0;
    for (int i = I.Tail + 1; i < P.Num(); i++)
        Path += (At(P, i) - At(P, i - 1)).Size();
    if (L < FMath::Max(5., R.FinishFraction * W - 1.0) || L > 3.5 * W || L < Path * R.MinStraightness)
        return;
    if (FMath::Abs(D.X) > FMath::Abs(D.Y) * 1.12)
        I.Finish = D.X > 0 ? EFinish::Right : EFinish::Left;
    else if (!Second && FMath::Abs(D.Y) > FMath::Abs(D.X) * 1.12)
        I.Finish = D.Y > 0 ? EFinish::Up : EFinish::Down;
}
ETechnique Inscription::Resolve(const FInscriptionTrace &I, const FWeaveRules &R)
{
    ETechnique Id = ETechnique::Count;
    if (I.Finish == EFinish::None)
        return Id;
    for (auto &T : R.Techniques)
        if (T.Schools == I.Schools && T.Finish == I.Finish)
        {
            if (Id != ETechnique::Count)
                return ETechnique::Count;
            Id = T.Id;
        }
    return Id;
}
TArray<FIntPoint> Inscription::Example(int32 First, int32 Second, EFinish Finish)
{
    TArray<FIntPoint> P{{0, 0}};
    for (int M : {First, Second})
    {
        if (!M)
            continue;
        TArray<V> Path;
        if (M == 1)
            for (int i = 0; i <= 24; i++)
                Path.Add(V(50 - 50 * FMath::Cos(i * PI / 12), 50 * FMath::Sin(i * PI / 12)));
        if (M == 2)
            Path = {{0, 0}, {-50, 90}, {-100, 0}, {0, 0}};
        if (M == 4)
            Path = {{0, 0}, {100, 0}, {100, 100}, {0, 100}, {0, 0}};
        if (M == 8)
            Path = {{0, 0}, {-50, 50}, {-100, 0}, {-50, -50}, {0, 0}};
        int N = M == 1 ? 1 : 6;
        for (int i = 1; i < Path.Num(); i++)
            for (int k = 1; k <= N; k++)
            {
                V Q = FMath::Lerp(Path[i - 1], Path[i], double(k) / N);
                P.Add(FIntPoint(FMath::RoundToInt(Q.X), FMath::RoundToInt(Q.Y)));
            }
    }
    const FIntPoint D[] = {{0, 35}, {35, 0}, {0, -35}, {-35, 0}};
    if (Finish != EFinish::None)
        P.Add(D[int(Finish)]);
    return P;
}

// Points in each press are relative to that press. Never reclassify a sealed loop.
void UArcaneWeaving::ReadStroke(FInscriptionTrace &Out, const FInscriptionTrace &Prior,
                                const TArray<FIntPoint> &Input) const
{
    FInscriptionTrace Fresh;
    Fresh.Points = Input;
    Inscription::Parse(Fresh, Rules);
    Fresh.Serial = Out.Serial;
    Fresh.Facing = Out.Facing;
    if (!Prior.Schools)
    {
        Out = MoveTemp(Fresh);
        return;
    }
    Out = Prior;
    Out.Serial = Fresh.Serial;
    Out.Facing = Fresh.Facing;
    Out.Sustained = false;
    Out.Finish = EFinish::None;
    const int Base = Out.Tail;
    Out.Points.SetNum(Base + 1);
    const auto Anchor = Out.Points.Last();
    double Length = 0;
    for (int i = 1; i < Input.Num(); i++)
    {
        Out.Points.Add(Input[i] + Anchor);
        Length += (At(Input, i) - At(Input, i - 1)).Size();
    }
    if (Fresh.Schools)
    {
        if (Prior.First == Prior.Schools && Fresh.First == Fresh.Schools && Fresh.First != Prior.First)
        {
            Out.Schools |= Fresh.First;
            Out.Tail = Base + Fresh.Tail;
            if (Fresh.Finish == EFinish::Left || Fresh.Finish == EFinish::Right)
                Out.Finish = Fresh.Finish;
        }
        return;
    }
    if (Input.IsEmpty())
        return;
    const auto D = At(Input, Input.Num() - 1);
    if (D.Size() < Rules.FlickDistance || D.Size() < Length * Rules.MinStraightness)
        return;
    if (FMath::Abs(D.X) > FMath::Abs(D.Y) * 1.12)
        Out.Finish = D.X > 0 ? EFinish::Right : EFinish::Left;
    else if (Prior.First == Prior.Schools && FMath::Abs(D.Y) > FMath::Abs(D.X) * 1.12)
        Out.Finish = D.Y > 0 ? EFinish::Up : EFinish::Down;
}

void UArcaneWeaving::BeginInk_Implementation(int32 Serial)
{
    const bool Resume = Phase == EWeavePhase::Drawing && Ink.Sustained && Now() < Until;
    if (!ASC() || Health() <= 0 || (!Resume && Phase != EWeavePhase::Neutral) || Serial <= Ink.Serial)
        return;
    SavedInk = Resume ? Ink : FInscriptionTrace{};
    Ink = SavedInk;
    Ink.Sustained = false;
    Ink.Serial = Serial;
    if (!Resume)
        Ink.Points.Add({0, 0});
    Ink.Facing = Mage()->GetControlRotation();
    if (Bot && Rival)
        Ink.Facing = (Rival->GetActorLocation() - Mage()->GetActorLocation()).Rotation();
    Ink.Facing.Roll = 0;
    Feedback.Reset();
    NextPreview = 0;
    if (!Resume)
        Enter(EWeavePhase::Drawing, Rules.DrawTimeout);
    else if (!SavedInk.Points.IsEmpty() && Rules.SteadyBetweenStrokes)
        Ink.Facing = SavedInk.Facing;
    Mage()->ForceNetUpdate();
}
void UArcaneWeaving::PreviewInk_Implementation(int32 Serial, const TArray<FIntPoint> &Points)
{
    if (Phase != EWeavePhase::Drawing || Ink.Serial != Serial || Ink.Sustained || Now() < NextPreview ||
        Points == Ink.Points || !Valid(Points))
        return;
    NextPreview = Now() + .045f;
    ReadStroke(Ink, SavedInk, Points);
    Mage()->ForceNetUpdate();
}
void UArcaneWeaving::FinishInk_Implementation(int32 Serial, const TArray<FIntPoint> &Points)
{
    if (Phase != EWeavePhase::Drawing || Ink.Serial != Serial || Ink.Sustained || !ASC())
        return;
    Feedback = TEXT("Close shape + straight finish");
    if (Valid(Points) && Now() <= Until)
    {
        ReadStroke(Ink, SavedInk, Points);
        if (Ink.Schools && Ink.Finish == EFinish::None && !Bot)
        {
            // A bad continuation can be retried, but cannot refresh the timer.
            // Preserve a completed seal after overshoot or an ambiguous flourish.
            if (Ink.Schools != SavedInk.Schools)
            {
                Ink.Points.SetNum(Ink.Tail + 1);
                Until = Now() + Rules.SustainSeconds;
                Feedback.Reset();
            }
            else if (SavedInk.Schools)
            {
                Ink = SavedInk;
                Ink.Serial = Serial;
                Feedback = TEXT("Try stroke again");
            }
            else
            {
                Enter(EWeavePhase::Recovery, Rules.CancelRecovery);
                return;
            }
            Ink.Sustained = true;
            Mage()->ForceNetUpdate();
            return;
        }
        auto Id = Inscription::Resolve(Ink, Rules);
        if (Id != ETechnique::Count)
        {
            const auto &T = Def(Id);
            if (Ends[int(Id)] > Now())
                Feedback = T.Label + FString::Printf(TEXT("  %.1fs cooldown"), Ends[int(Id)] - Now());
            else if (Mana() < T.Cost)
                Feedback = TEXT("Low mana");
            else
            {
                Current = Id;
                Feedback.Reset();
                // Time spent drawing counts toward the construction commitment.
                float Left = T.Construction - (Now() - Started);
                if (Left > 0)
                    Enter(EWeavePhase::Constructing, Left);
                else
                    Enter(EWeavePhase::Ready, Rules.HoldSeconds);
                Mage()->ForceNetUpdate();
                return;
            }
        }
    }
    Enter(EWeavePhase::Recovery, Rules.CancelRecovery);
}
