// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Physics/PhysicsComponents.h"

#include "Engine/Scene/FieldVisitor.h"

namespace Engine
{

	static constexpr FieldOptions NotNegative = { .Min = 0.0f, .Step = 0.01f };
	static constexpr FieldOptions Length = { .Min = 0.001f, .Step = 0.01f };
	static constexpr FieldOptions GroupNumber = { .Min = 0.0f, .Max = 15.0f };
	static constexpr std::array<std::string_view, 3> BodyTypes = { "Static", "Kinematic", "Dynamic" };

	void RigidBodyComponent::VisitFields(FieldVisitor& fields)
	{
		const bool isDynamic = Type == BodyType::Dynamic;
		const bool isMoving = Type != BodyType::Static;
		fields.Visit("Type", Type, BodyTypes);
		fields.When(isDynamic).Visit("Mass", Mass, { .Min = 0.001f, .Step = 0.1f });
		fields.When(isDynamic).Visit("GravityFactor", GravityFactor, { .Step = 0.01f });
		fields.When(isDynamic).Visit("LinearDamping", LinearDamping, NotNegative);
		fields.When(isDynamic).Visit("AngularDamping", AngularDamping, NotNegative);
		fields.When(isDynamic).Visit("LocksRotation", LocksRotation);
		fields.When(isDynamic).Visit("IsFast", IsFast);
		fields.When(isDynamic).Visit("IsCentered", IsCentered);
		fields.When(isMoving).Visit("Velocity", Velocity);
		fields.When(isMoving).Visit("AngularVelocity", AngularVelocity);
	}

	void ColliderComponent::VisitFields(FieldVisitor& fields)
	{
		static constexpr std::array<std::string_view, 6> shapes = { "Box",		"Sphere", "Capsule",
																	"Cylinder", "Hull",	  "Mesh" };
		fields.Visit("Shape", Shape, shapes);
		fields.Visit("Center", Center, { .Step = 0.01f });
		const bool isTall = Shape == ShapeType::Capsule || Shape == ShapeType::Cylinder;
		const bool hasMesh = Shape == ShapeType::Hull || Shape == ShapeType::Mesh;
		fields.When(Shape == ShapeType::Box).Visit("Size", Size, Length);
		fields.When(Shape == ShapeType::Sphere || isTall).Visit("Radius", Radius, Length);
		fields.When(isTall).Visit("Height", Height, Length);
		fields.When(hasMesh).Visit("Mesh", Mesh, AssetType::Mesh);
		fields.Visit("Friction", Friction, NotNegative);
		fields.Visit("Bounciness", Bounciness, { .Min = 0.0f, .Max = 1.0f, .Step = 0.01f });
		fields.Visit("IsTrigger", IsTrigger);
		fields.Visit("Group", Group, GroupNumber);
	}

	void RigidBody2DComponent::VisitFields(FieldVisitor& fields)
	{
		const bool isDynamic = Type == BodyType::Dynamic;
		const bool isMoving = Type != BodyType::Static;
		fields.Visit("Type", Type, BodyTypes);
		fields.When(isDynamic).Visit("Mass", Mass, { .Min = 0.001f, .Step = 0.1f });
		fields.When(isDynamic).Visit("GravityFactor", GravityFactor, { .Step = 0.01f });
		fields.When(isDynamic).Visit("LinearDamping", LinearDamping, NotNegative);
		fields.When(isDynamic).Visit("AngularDamping", AngularDamping, NotNegative);
		fields.When(isDynamic).Visit("LocksRotation", LocksRotation);
		fields.When(isDynamic).Visit("IsFast", IsFast);
		fields.When(isMoving).Visit("Velocity", Velocity);
		fields.When(isMoving).Visit("AngularVelocity", AngularVelocity);
	}

	void Collider2DComponent::VisitFields(FieldVisitor& fields)
	{
		static constexpr std::array<std::string_view, 3> shapes = { "Box", "Circle", "Capsule" };
		fields.Visit("Shape", Shape, shapes);
		fields.Visit("Center", Center, { .Step = 0.01f });
		fields.When(Shape != ShapeType::Circle).Visit("Size", Size, Length);
		fields.When(Shape == ShapeType::Circle).Visit("Radius", Radius, Length);
		fields.Visit("Friction", Friction, NotNegative);
		fields.Visit("Bounciness", Bounciness, { .Min = 0.0f, .Max = 1.0f, .Step = 0.01f });
		fields.Visit("IsTrigger", IsTrigger);
		fields.Visit("Group", Group, GroupNumber);
	}

}
