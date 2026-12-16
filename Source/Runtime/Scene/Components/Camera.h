#pragma once

#include "Core/Math/Matrix.h"
#include "Core/Tickable.h"
#include "Misc/MessageHandler.h"

class Camera : public MessageHandler, public ITickable
{
public:
	enum class EMode : uint8_t
	{
		FirstPerson,
		ModelViewer
	};

	Camera() = default;

	Camera(EMode Mode)
		: Camera(Mode, Math::Vector3(0.0f, 0.0f, 0.0f), Math::Vector3(0.0f, 0.0f, 1.0f), Math::PI_Div4, 1.0, 1.0f, 1000.0f)
	{
	}

	Camera(EMode Mode, const Math::Vector3& Eye, const Math::Vector3& LookAt, float FOV, float Aspect, float NearPlane, float FarPlane)
		: DefaultEye(Eye)
		, DefaultLookAt(LookAt)
		, Mode(Mode)
	{
		SetLookAt(Eye, LookAt);

		SetPerspective(FOV, Aspect, NearPlane, FarPlane);
	}

	virtual ~Camera() = default;

	inline void SetMode(EMode InMode) { this->Mode = InMode; }
	inline const Math::Matrix& GetWorldMatrix() const { return WorldMatrix; }
	inline const Math::Matrix& GetViewMatrix() const { return View; }
	inline const Math::Matrix& GetProjectionMatrix() const { return Projection; }
	inline const Math::Vector3& GetEyePosition() const { return Eye; }
	inline const Math::Vector3& GetLookAt() const { return LookAt; }
	inline Math::Matrix GetViewProjectionMatrix() const { return View * Projection; }

	inline void SetClipToBoundary(bool Clip, const Math::Vector3& Min, const Math::Vector3& Max)
	{
		ClipToBoundary = Clip;
		MinBoundary = Min;
		MaxBoundary = Max;
	}

	inline void SetSpeed(float InRotationSpeed = 0.01f, float InMoveSpeed = 5.0f)
	{
		this->RotationSpeed = InRotationSpeed;
		this->MoveSpeed = InMoveSpeed;
	}

	inline void SetPerspective(float FOV, float InAspect, float InNearPlane, float InFarPlane)
	{
		Fov = FOV;
		this->Aspect = InAspect;
		this->NearPlane = InNearPlane;
		this->FarPlane = InFarPlane;

		Projection = Math::Matrix::PerspectiveFovLH(FOV, InAspect, InNearPlane, InFarPlane);
	}

	inline void Reset()
	{
		SetLookAt(DefaultEye, DefaultLookAt);

		if (Mode == EMode::ModelViewer)
		{
			QuatCurrent.Identity();
			QuatLast.Identity();
		}
	}

	void SetRadius(float InRadius) { assert(Mode == EMode::ModelViewer); this->Radius = InRadius; }

	void SetLookAt(const Math::Vector3& InEye, const Math::Vector3& InLookAt);

	//void OnMouseEvent(const MouseEvent& Mouse) override;

	//void OnKeyEvent(const KeyEvent& Keyboard) override;

	//void OnWindowResized(uint32_t Width, uint32_t Height) override;

	void Tick(float ElapsedSeconds) override final;

	void FocusToBounds(const Math::AABB& Bounds);

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(
			CEREAL_NVP(Eye),
			CEREAL_NVP(LookAt),
			CEREAL_NVP(DefaultEye),
			CEREAL_NVP(DefaultLookAt),
			CEREAL_NVP(MinBoundary),
			CEREAL_NVP(MaxBoundary),
			CEREAL_NVP(ModelCenter),
			CEREAL_NVP(Fov),
			CEREAL_NVP(Aspect),
			CEREAL_NVP(NearPlane),
			CEREAL_NVP(FarPlane),
			CEREAL_NVP(RotationSpeed),
			CEREAL_NVP(MoveSpeed),
			CEREAL_NVP(Yaw),
			CEREAL_NVP(Pitch),
			CEREAL_NVP(Mode),
			CEREAL_NVP(ClipToBoundary)
		);
	}
protected:
	enum EMovement
	{
		StrafeLeft,
		StrafeRight,
		Forward,
		Backward,
		Up,
		Down,
		Max
	};

	struct KeyboardMovements
	{
		Math::Vector3 Delta;
	};

	struct MouseMovements
	{
		int32_t WheelDelta = 0;
		Math::Vector2 PosDelta;
		Math::Vector2 LastPos;
		bool WheelMove = false;

		std::array<std::pair<bool, bool>, 3ull> Buttons;

		inline void SetButton(EMouseButton Button, bool ButtonDown) { Buttons[static_cast<uint32_t>(Button)].first = ButtonDown; }
		inline const bool IsButtonDown(EMouseButton Button) const { return Buttons[static_cast<uint32_t>(Button)].first; }
		inline void SetButtonDoubleClicked(EMouseButton Button, bool Clicked) { Buttons[static_cast<uint32_t>(Button)].second = Clicked; }
		inline const bool IsButtonDoubleClicked(EMouseButton Button) const { return Buttons[static_cast<uint32_t>(Button)].second; }
	};

	void UpdateMouseDelta();

	Math::Vector3 ScaleToScreenPosition(float X, float Y);

	Math::Matrix WorldMatrix;
	Math::Matrix View;
	Math::Matrix InverseView;
	Math::Matrix Projection;
	Math::Vector3 Eye;
	Math::Vector3 LookAt;
	Math::Vector3 DefaultEye;
	Math::Vector3 DefaultLookAt;
	Math::Vector3 MinBoundary;
	Math::Vector3 MaxBoundary;
	Math::Vector2 RotVelocity;
	Math::Vector3 Velocity;
	Math::Vector3 VelocityDrag;
	Math::Vector3 ModelCenter;
	Math::Vector2 Center;
	Math::Vector3 LastPos;

	float Fov = 0.0f;
	float Aspect = 1.0f;
	float NearPlane = 0.0f;
	float FarPlane = 0.0f;
	float RotationSpeed = 0.01f;
	float MoveSpeed = 5.0f;
	float Yaw = 0.0f;
	float Pitch = 0.0f;
	uint32_t FrameCountToSmooth = 2u;
	float DragTimerToZero = 0.25f;
	float DragTimer = 0.0f;

	float Radius = 5.0f;
	float DefaultRadius = 5.0f;
	float MinRadius = 1.0f;
	float MaxRadius = std::numeric_limits<float>::max();

	Math::Quaternion QuatLast;
	Math::Quaternion QuatCurrent;

	EMode Mode = EMode::FirstPerson;
	bool ClipToBoundary = false;
	
	KeyboardMovements KeyboardInput;
	MouseMovements MouseInput;
};
