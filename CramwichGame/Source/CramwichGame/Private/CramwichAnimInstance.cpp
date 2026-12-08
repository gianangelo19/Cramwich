#include "CramwichAnimInstance.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "Animation/AnimNodeBase.h"
#include "BonePose.h"

void UCramwichAnimInstance::SetupClips(const FString& Name)
{
	static const TCHAR* ClipNames[] = { TEXT("Idle"), TEXT("Run"), TEXT("Attack"), TEXT("Hit"), TEXT("Death") };
	Clips.SetNum((int32)ECramwichClip::MAX);
	for (int32 i = 0; i < (int32)ECramwichClip::MAX; ++i)
	{
		const FString Path = FString::Printf(TEXT("/Game/Cramwich/Characters/%s/A_%s_%s.A_%s_%s"), *Name, *Name, ClipNames[i], *Name, ClipNames[i]);
		Clips[i] = LoadObject<UAnimSequence>(nullptr, *Path);
	}
	CurClip = ECramwichClip::MAX;
	SwitchTo(ECramwichClip::Idle, 1.f, true);
	Blend = 1.f;
	Cur.Time = FMath::FRand() * 2.f; // desync crowds
}

float UCramwichAnimInstance::GetClipLength(ECramwichClip Clip) const
{
	const int32 I = (int32)Clip;
	return Clips.IsValidIndex(I) && Clips[I] ? Clips[I]->GetPlayLength() : 0.5f;
}

void UCramwichAnimInstance::SwitchTo(ECramwichClip Clip, float Rate, bool bLoop)
{
	const int32 I = (int32)Clip;
	if (!Clips.IsValidIndex(I) || !Clips[I])
	{
		return;
	}
	Prev = Cur;
	Cur.Seq = Clips[I];
	Cur.Time = 0.f;
	Cur.Rate = Rate;
	Cur.bLoop = bLoop;
	CurClip = Clip;
	Blend = Prev.Seq ? 0.f : 1.f;
}

void UCramwichAnimInstance::SetLocomotion(float InSpeed, float RunReferenceSpeed)
{
	Speed = InSpeed;
	RunRef = FMath::Max(RunReferenceSpeed, 1.f);
}

void UCramwichAnimInstance::PlayOneShot(ECramwichClip Clip, float Rate)
{
	if (CurClip == ECramwichClip::Death)
	{
		return;
	}
	SwitchTo(Clip, Rate, false);
	bOneShot = true;
}

void UCramwichAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	if (!Cur.Seq)
	{
		return;
	}
	const float Len = Cur.Seq->GetPlayLength();
	Cur.Time += DeltaSeconds * Cur.Rate;
	if (Cur.bLoop)
	{
		Cur.Time = FMath::Fmod(Cur.Time, FMath::Max(Len, 0.01f));
	}
	else if (Cur.Time >= Len)
	{
		Cur.Time = Len;
		if (bOneShot && CurClip != ECramwichClip::Death)
		{
			bOneShot = false;
			CurClip = ECramwichClip::MAX; // fall through to locomotion below
		}
	}
	if (Prev.Seq)
	{
		const float PLen = Prev.Seq->GetPlayLength();
		Prev.Time += DeltaSeconds * Prev.Rate;
		Prev.Time = Prev.bLoop ? FMath::Fmod(Prev.Time, FMath::Max(PLen, 0.01f)) : FMath::Min(Prev.Time, PLen);
	}
	Blend = FMath::Min(1.f, Blend + DeltaSeconds / FMath::Max(BlendTime, 0.01f));

	// locomotion when no one-shot is playing
	if (!bOneShot && CurClip != ECramwichClip::Death)
	{
		const bool bRun = Speed > 40.f;
		const ECramwichClip Want = bRun ? ECramwichClip::Run : ECramwichClip::Idle;
		if (CurClip != Want)
		{
			SwitchTo(Want, 1.f, true);
		}
		if (bRun)
		{
			Cur.Rate = FMath::Clamp(Speed / RunRef, 0.6f, 2.2f);
		}
	}
}

void FCramwichAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	const UCramwichAnimInstance* A = CastChecked<UCramwichAnimInstance>(InAnimInstance);
	Cur = A->Cur;
	Prev = A->Prev;
	Blend = A->Blend;
	StackHeight = A->StackHeight;
	PropScale = A->PropScale;
}

static void AddComponentSpaceZ(FCompactPose& Pose, const FName Bone, float Z)
{
	const FBoneContainer& BC = Pose.GetBoneContainer();
	const int32 SkelIndex = BC.GetPoseBoneIndexForBoneName(Bone);
	if (SkelIndex == INDEX_NONE)
	{
		return;
	}
	const FCompactPoseBoneIndex CIdx = BC.MakeCompactPoseIndex(FMeshPoseBoneIndex(SkelIndex));
	if (CIdx == INDEX_NONE)
	{
		return;
	}
	// rotation of the parent chain in component space, so "up" means up for the sandwich
	FQuat ParentRot = FQuat::Identity;
	FCompactPoseBoneIndex P = BC.GetParentBoneIndex(CIdx);
	TArray<FCompactPoseBoneIndex, TInlineAllocator<8>> Chain;
	while (P != INDEX_NONE)
	{
		Chain.Add(P);
		P = BC.GetParentBoneIndex(P);
	}
	// and its scale: the Blender rig exports with a 100x rest scale, which would multiply the lift
	float ParentScale = 1.f;
	for (int32 i = Chain.Num() - 1; i >= 0; --i)
	{
		ParentRot = ParentRot * Pose[Chain[i]].GetRotation();
		ParentScale *= Pose[Chain[i]].GetScale3D().GetAbsMax();
	}
	ParentScale = ParentScale > KINDA_SMALL_NUMBER ? ParentScale : 1.f;
	Pose[CIdx].AddToTranslation(ParentRot.UnrotateVector(FVector(0, 0, Z)) / ParentScale);
}

static void ScaleBone(FCompactPose& Pose, const FName Bone, float S)
{
	const FBoneContainer& BC = Pose.GetBoneContainer();
	const int32 SkelIndex = BC.GetPoseBoneIndexForBoneName(Bone);
	if (SkelIndex == INDEX_NONE)
	{
		return;
	}
	const FCompactPoseBoneIndex CIdx = BC.MakeCompactPoseIndex(FMeshPoseBoneIndex(SkelIndex));
	if (CIdx == INDEX_NONE)
	{
		return;
	}
	Pose[CIdx].SetScale3D(Pose[CIdx].GetScale3D() * S);
}

bool FCramwichAnimProxy::Evaluate(FPoseContext& Output)
{
	if (!Cur.Seq)
	{
		Output.ResetToRefPose();
		return true;
	}
	FAnimationPoseData PoseData(Output);
	Cur.Seq->GetAnimationPose(PoseData, FAnimExtractContext(double(Cur.Time), false, FDeltaTimeRecord(), Cur.bLoop));
	if (Prev.Seq && Blend < 1.f)
	{
		FPoseContext PrevPose(Output);
		FAnimationPoseData PrevData(PrevPose);
		Prev.Seq->GetAnimationPose(PrevData, FAnimExtractContext(double(Prev.Time), false, FDeltaTimeRecord(), Prev.bLoop));
		FAnimationRuntime::BlendTwoPosesTogetherInPlace(PoseData, PrevData, Blend);
	}
	if (StackHeight > 0.01f)
	{
		AddComponentSpaceZ(Output.Pose, FName("lid_lift"), StackHeight);
		AddComponentSpaceZ(Output.Pose, FName("face_lift"), StackHeight * 0.5f);
	}
	if (PropScale < 0.999f)
	{
		ScaleBone(Output.Pose, FName("prop"), PropScale);
	}
	return true;
}
