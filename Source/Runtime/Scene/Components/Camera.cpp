#include "Scene/Components/Camera.h"
#include "Application/Application.h"

void Camera::SetLookAt(const Math::Vector3& InEye, const Math::Vector3& InLookAt)
{
	const Math::Vector3 Up(0.0f, 1.0f, 0.0f);

	this->Eye = InEye;
	this->LookAt = InLookAt;

	View = Math::Matrix::LookAtLH(InEye, InLookAt, Up);
	InverseView = Math::Matrix::Inverse(View);

	Math::Vector4 ZBasis = InverseView.Row(2);

	Yaw = std::atan2f(ZBasis.x, ZBasis.z);
	Pitch = -std::atan2f(ZBasis.y, std::sqrtf(ZBasis.z * ZBasis.z + ZBasis.x * ZBasis.x));

	if (Mode == EMode::ModelViewer)
	{
		Math::Matrix Rotate = Math::Matrix::LookAtLH(InEye, InLookAt, Up);
		QuatCurrent.RotationMatrix(Rotate);

		auto EyeToPoint = InLookAt - InEye;
		SetRadius(EyeToPoint.Length());
	}
}

//void Camera::OnKeyEvent(const KeyEvent& Event)
//{
//	if (Event.KeyState == EKeyState::Down)
//	{
//		switch (Event.Key)
//		{
//		case EKeyboardKey::A:
//		case EKeyboardKey::Left:
//			KeyboardInput.Delta.x += 1.0f;  /// Strafe Left
//			break;
//		case EKeyboardKey::D:
//		case EKeyboardKey::Right:
//			KeyboardInput.Delta.x -= 1.0f;  /// Strafe Right
//			break;
//		case EKeyboardKey::W:
//		case EKeyboardKey::Up:
//			KeyboardInput.Delta.z += 1.0f;  /// Move Forward
//			break;
//		case EKeyboardKey::S:
//		case EKeyboardKey::Down:
//			KeyboardInput.Delta.z -= 1.0f;  /// Move Backward
//			break;
//		case EKeyboardKey::Q:
//			KeyboardInput.Delta.y += 1.0f;  /// Move Up
//			break;
//		case EKeyboardKey::E:
//			KeyboardInput.Delta.y -= 1.0f;  /// Move Down
//			break;
//		case EKeyboardKey::Home:
//			Reset();
//			break;
//		}
//	}
//	else
//	{
//		KeyboardInput.Delta = Math::Vector3();
//	}
//}

void Camera::UpdateMouseDelta()
{
	if (MouseInput.IsButtonDown(EMouseButton::Left))
	{
		//Math::Vector2 CursorPos = PlatformMisc::GetCursorPosition();
		Math::Vector2 CursorPos;

		auto Delta = CursorPos - MouseInput.LastPos;
		MouseInput.LastPos = CursorPos;
		/// Smooth the relative mouse data over a few frames so it isn't 
		/// jerky when moving slowly at low frame rates.
		float PercentNew = 1.0f / FrameCountToSmooth;
		float PercentOld = 1.0f - PercentNew;

		MouseInput.PosDelta = MouseInput.PosDelta * PercentOld + Delta * PercentNew;

		RotVelocity = MouseInput.PosDelta * RotationSpeed;
	}
}

Math::Vector3 Camera::ScaleToScreenPosition(float X, float Y)
{
	float Sx = -(X - Center.x) / (Radius * Center.x);
	float Sy = (Y - Center.y) / (Radius * Center.y);

	float Magnitude = Sx * Sx + Sy * Sy;

	if (Magnitude > 1.0f)
	{
		float Scale = 1.0f / std::sqrtf(Magnitude);
		return Math::Vector3(Sx * Scale, Sy * Scale);
	}

	return Math::Vector3(Sx, Sy, std::sqrtf(1.0f - Magnitude));
}

//void Camera::OnMouseEvent(const MouseEvent& Mouse)
//{
//	static uint32_t Counter = 0u;
//
//	if (Mouse.Button != EMouseButton::None)
//	{
//		MouseInput.SetButton(Mouse.Button, Mouse.State == EKeyState::Down);
//		MouseInput.SetButtonDoubleClicked(Mouse.Button, Mouse.State == EKeyState::DoubleClick);
//	}
//
//	switch (Mouse.Button)
//	{
//	case EMouseButton::LButton:
//		if (Mouse.State != EKeyState::Up)
//		{
//			MouseInput.LastPos = System::GetCurrentCursorPosition();
//			LastPos = ScaleToScreenPosition(Mouse.Position.x, Mouse.Position.y);
//			QuatLast = QuatCurrent;
//		}
//		break;
//	case EMouseButton::RButton:
//		if (Mouse.State != EKeyState::Up)
//		{
//			MouseInput.LastPos = System::GetCurrentCursorPosition();
//		}
//		break;
//	case EMouseButton::MButton:
//		if (Mouse.State != EKeyState::Up)
//		{
//			MouseInput.LastPos = System::GetCurrentCursorPosition();
//		}
//		break;
//	}
//
//	MouseInput.WheelMove = Mouse.WheelDelta != 0;
//	MouseInput.WheelDelta += Mouse.WheelDelta;
//
//	if (MouseInput.IsButtonDown(EMouseButton::LButton) && Mouse.IsMoving)
//	{
//		Math::Vector3 currentPos = ScaleToScreenPosition(Mouse.Position.x, Mouse.Position.y);
//		Math::Vector3 corss = LastPos.Cross(currentPos);
//		QuatCurrent = QuatLast * Math::Quaternion(corss.x, corss.y, corss.z, LastPos.Dot(currentPos));
//	}
//}

//void Camera::OnWindowResized(uint32_t Width, uint32_t Height)
//{
//	SetPerspective(Fov, static_cast<float>(Width) / Height, NearPlane, FarPlane);
//
//	Center.x = Width / 2.0f;
//	Center.y = Height / 2.0f;
//}

void Camera::Tick(float ElapsedSeconds)
{
	/// Normalize vector so if moving 2 dirs (left & forward), 
	/// the camera doesn't move faster than if moving in 1 dir
	Math::Vector3 Accel = Normalize(KeyboardInput.Delta) * MoveSpeed;

	if (Accel.LengthSq() > 0.0f)
	{
		DragTimer = DragTimerToZero;
		VelocityDrag = Velocity / DragTimer;
		Velocity = Accel;
	}
	else
	{
		if (DragTimer > 0.0f)
		{
			Velocity -= VelocityDrag * ElapsedSeconds;
			DragTimer -= ElapsedSeconds;
		}
		else
		{
			Velocity = Math::Vector3();
		}
	}

	Math::Vector3 PosDelta = Velocity * ElapsedSeconds;

	UpdateMouseDelta();

	if (Mode == EMode::FirstPerson)
	{
		if (MouseInput.IsButtonDown(EMouseButton::Left))
		{
			Yaw += RotVelocity.x;
			Pitch += RotVelocity.y;

			Pitch = std::min(Math::PI_Div2, std::max(-Math::PI_Div2, Pitch));
		}

		Math::Matrix Rot = Math::Matrix::RotationRollPitchYaw(Pitch, Yaw, 0.0f);

		Math::Vector3 WorldUp(0.0f, 1.0f, 0.0f);
		Math::Vector3 WorldHead(0.0f, 0.0f, 1.0f);

		WorldUp.TransformCoord(Rot);
		WorldHead.TransformCoord(Rot);
		PosDelta.TransformCoord(Rot);

		Eye += PosDelta;
		if (ClipToBoundary)
		{
			Eye = Eye.Clamp(MinBoundary, MaxBoundary);
		}

		LookAt = Eye + WorldHead;

		View = Math::Matrix::LookAtLH(Eye, LookAt, WorldUp);
		InverseView = Math::Matrix::Inverse(View);
	}
	else if (Mode == EMode::ModelViewer)
	{
		if (MouseInput.WheelMove)
		{
			Radius -= MouseInput.WheelDelta * Radius * 0.1f;
			Radius = Math::Clamp(Radius, MinRadius, MaxRadius);
			MouseInput.WheelDelta = 0;
		}

		Math::Matrix rot = Math::Matrix::Inverse(QuatCurrent.GetRotationMatrix());

		Math::Vector3 WorldUp(0.0f, 1.0f, 0.0f);
		Math::Vector3 WorldAhead(0.0f, 0.0f, 1.0f);
		WorldUp.TransformCoord(rot);
		WorldAhead.TransformCoord(rot);
		PosDelta.TransformCoord(rot);

		LookAt += PosDelta;
		if (ClipToBoundary)
		{
			LookAt = LookAt.Clamp(MinBoundary, MaxBoundary);
		}

		Eye = LookAt - WorldAhead * Radius;

		View = Math::Matrix::LookAtLH(Eye, LookAt, WorldUp);
		InverseView = Math::Matrix::Inverse(View);
	}
}

void Camera::FocusToBounds(const Math::AABB& Bounds)
{
	auto BoundsCenter = Bounds.GetCenter();
	auto Extents = Bounds.GetExtents();
	auto Expand = Extents * 1.5f;

	auto EyePosition = Math::Vector3(BoundsCenter.x, BoundsCenter.y + Expand.y, BoundsCenter.z + Expand.z);

	SetLookAt(BoundsCenter, EyePosition);
}
