enum EATH_GrassCutterShape
{
	CIRCLE = 0,
	BOX = 1
}

[ComponentEditorProps(category: "GameScripted/Editor", description: "Flattens grass and ground foliage in a configurable circle or box area.")]
class ATH_GrassCutterComponentClass : ScriptComponentClass
{
}

class ATH_GrassCutterComponent : ScriptComponent
{
	static const float MIN_RADIUS = 1.0;
	static const float MAX_RADIUS = 15.0;
	static const float DEFAULT_RADIUS = 5.0;

	static const float MIN_BOX_SIZE = 1.0;
	static const float MAX_BOX_SIZE = 30.0;
	static const float DEFAULT_BOX_SIZE = 10.0;

	protected static const float FLATTEN_HEIGHT = 5.0;
	protected static const float FLATTEN_STRENGTH = 1.0;
	protected static const float FLATTEN_FALLOFF = 1.0;

	protected static const float MIN_CULL_DISTANCE = 150.0;
	protected static const float CULL_DISTANCE_MARGIN = 30.0;

	protected static const float OUTLINE_HEIGHT_OFFSET = 0.15;
	protected static const int OUTLINE_CIRCLE_SEGMENTS = 32;
	protected static const int OUTLINE_CIRCLE_POINT_COUNT = 33;
	protected static const int OUTLINE_BOX_EDGE_SUBDIVS = 6;
	protected static const int OUTLINE_BOX_POINT_COUNT = 25;
	protected static const int OUTLINE_COLOR_SELECTED = 0xFF44FF66;
	protected static const int OUTLINE_COLOR_HOVERED = 0xCC88FF99;

	[Attribute("0", UIWidgets.ComboBox, desc: "Area shape used to flatten grass.", enums: ParamEnumArray.FromEnum(EATH_GrassCutterShape), category: "Grass Cutter"), RplProp()]
	protected EATH_GrassCutterShape m_eShape;

	[Attribute("5", UIWidgets.Slider, desc: "Radius in meters when Shape is Circle.", params: "1 15 1", category: "Grass Cutter"), RplProp()]
	protected float m_fRadius;

	[Attribute("10", UIWidgets.Slider, desc: "Width (X axis) in meters when Shape is Box.", params: "1 30 1", category: "Grass Cutter"), RplProp()]
	protected float m_fWidth;

	[Attribute("10", UIWidgets.Slider, desc: "Length (Z axis) in meters when Shape is Box.", params: "1 30 1", category: "Grass Cutter"), RplProp()]
	protected float m_fLength;

	protected SCR_EditableEntityComponent m_EditableEntity;

	//------------------------------------------------------------------------------------------------
	EATH_GrassCutterShape GetShape()
	{
		return m_eShape;
	}

	//------------------------------------------------------------------------------------------------
	void SetShape(EATH_GrassCutterShape shape)
	{
		if (shape != EATH_GrassCutterShape.CIRCLE && shape != EATH_GrassCutterShape.BOX)
			shape = EATH_GrassCutterShape.CIRCLE;

		if (m_eShape == shape)
			return;

		m_eShape = shape;
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	float GetRadius()
	{
		return m_fRadius;
	}

	//------------------------------------------------------------------------------------------------
	void SetRadius(float radius)
	{
		float clamped = Math.Clamp(radius, MIN_RADIUS, MAX_RADIUS);
		if (m_fRadius == clamped)
			return;

		m_fRadius = clamped;
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	float GetWidth()
	{
		return m_fWidth;
	}

	//------------------------------------------------------------------------------------------------
	void SetWidth(float width)
	{
		float clamped = Math.Clamp(width, MIN_BOX_SIZE, MAX_BOX_SIZE);
		if (m_fWidth == clamped)
			return;

		m_fWidth = clamped;
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	float GetLength()
	{
		return m_fLength;
	}

	//------------------------------------------------------------------------------------------------
	void SetLength(float length)
	{
		float clamped = Math.Clamp(length, MIN_BOX_SIZE, MAX_BOX_SIZE);
		if (m_fLength == clamped)
			return;

		m_fLength = clamped;
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);

		if (m_fRadius < MIN_RADIUS)
			m_fRadius = DEFAULT_RADIUS;
		if (m_fWidth < MIN_BOX_SIZE)
			m_fWidth = DEFAULT_BOX_SIZE;
		if (m_fLength < MIN_BOX_SIZE)
			m_fLength = DEFAULT_BOX_SIZE;

		// Dedicated console servers do not render foliage or GM wireframes.
		if (System.IsConsoleApp())
			return;

		SetEventMask(owner, EntityEvent.INIT | EntityEvent.FRAME);
	}

	//------------------------------------------------------------------------------------------------
	override void EOnInit(IEntity owner)
	{
		super.EOnInit(owner);
		m_EditableEntity = SCR_EditableEntityComponent.Cast(owner.FindComponent(SCR_EditableEntityComponent));
	}

	//------------------------------------------------------------------------------------------------
	override void EOnFrame(IEntity owner, float timeSlice)
	{
		if (!GetGame().InPlayMode())
			return;

		if (SCR_EditablePreviewComponent.Cast(owner.FindComponent(SCR_EditablePreviewComponent)))
			return;

		BaseWorld world = owner.GetWorld();
		GenericWorldEntity worldEntity = GetGame().GetWorldEntity();
		if (!world || !worldEntity)
			return;

		vector pos = owner.GetOrigin();
		pos[1] = world.GetSurfaceY(pos[0], pos[2]);

		if (IsWithinCameraGrassRange(world, pos))
		{
			GenericTerrainEntity terrain = worldEntity.GetTerrain(pos[0], pos[2]);
			if (terrain)
			{
				if (m_eShape == EATH_GrassCutterShape.CIRCLE)
				{
					float diameter = Math.Clamp(m_fRadius, MIN_RADIUS, MAX_RADIUS) * 2.0;
					terrain.AffectFoliageCircle(pos, vector.Zero, FLATTEN_HEIGHT, diameter, FLATTEN_STRENGTH, FLATTEN_FALLOFF, true, false);
				}
				else
				{
					float width = Math.Clamp(m_fWidth, MIN_BOX_SIZE, MAX_BOX_SIZE);
					float length = Math.Clamp(m_fLength, MIN_BOX_SIZE, MAX_BOX_SIZE);
					float angleRAD = owner.GetYawPitchRoll()[0] * Math.DEG2RAD;
					terrain.AffectFoliageRect(pos, vector.Zero, FLATTEN_HEIGHT, width, length, 0.0, angleRAD, FLATTEN_STRENGTH, FLATTEN_FALLOFF, true, false);
				}
			}
		}

		DrawEditorOutlineIfActive(owner, world, pos);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsWithinCameraGrassRange(BaseWorld world, vector centerPos)
	{
		vector camMat[4];
		world.GetCurrentCamera(camMat);

		float maxExtent = Math.Clamp(m_fRadius, MIN_RADIUS, MAX_RADIUS);
		if (m_eShape == EATH_GrassCutterShape.BOX)
		{
			float halfW = Math.Clamp(m_fWidth, MIN_BOX_SIZE, MAX_BOX_SIZE) * 0.5;
			float halfL = Math.Clamp(m_fLength, MIN_BOX_SIZE, MAX_BOX_SIZE) * 0.5;
			maxExtent = Math.Sqrt(halfW * halfW + halfL * halfL);
		}

		float grassDist = GetGame().GetGrassDistance();
		if (grassDist < MIN_CULL_DISTANCE)
			grassDist = MIN_CULL_DISTANCE;

		float maxRange = grassDist + maxExtent + CULL_DISTANCE_MARGIN;
		float dx = camMat[3][0] - centerPos[0];
		float dz = camMat[3][2] - centerPos[2];
		return (dx * dx + dz * dz) <= (maxRange * maxRange);
	}

	//------------------------------------------------------------------------------------------------
	protected void DrawEditorOutlineIfActive(IEntity owner, BaseWorld world, vector centerPos)
	{
		SCR_EditorManagerEntity editorManager = SCR_EditorManagerEntity.GetInstance();
		if (!editorManager || !editorManager.IsOpened())
			return;

		if (!m_EditableEntity)
			m_EditableEntity = SCR_EditableEntityComponent.Cast(owner.FindComponent(SCR_EditableEntityComponent));

		if (!m_EditableEntity)
			return;

		bool isSelected = m_EditableEntity.HasEntityState(EEditableEntityState.SELECTED);
		bool isHovered = m_EditableEntity.HasEntityState(EEditableEntityState.HOVER);
		if (!isSelected && !isHovered)
			return;

		int color = OUTLINE_COLOR_HOVERED;
		if (isSelected)
			color = OUTLINE_COLOR_SELECTED;

		if (m_eShape == EATH_GrassCutterShape.CIRCLE)
			DrawCircleOutline(world, centerPos, Math.Clamp(m_fRadius, MIN_RADIUS, MAX_RADIUS), color);
		else
			DrawBoxOutline(world, centerPos, Math.Clamp(m_fWidth, MIN_BOX_SIZE, MAX_BOX_SIZE), Math.Clamp(m_fLength, MIN_BOX_SIZE, MAX_BOX_SIZE), owner.GetYawPitchRoll()[0] * Math.DEG2RAD, color);
	}

	//------------------------------------------------------------------------------------------------
	protected void DrawCircleOutline(BaseWorld world, vector centerPos, float radius, int color)
	{
		vector points[OUTLINE_CIRCLE_POINT_COUNT];
		float step = Math.PI2 / OUTLINE_CIRCLE_SEGMENTS;

		for (int i = 0; i <= OUTLINE_CIRCLE_SEGMENTS; i++)
		{
			float angle = i * step;
			float x = centerPos[0] + Math.Cos(angle) * radius;
			float z = centerPos[2] + Math.Sin(angle) * radius;
			float y = world.GetSurfaceY(x, z) + OUTLINE_HEIGHT_OFFSET;
			points[i] = Vector(x, y, z);
		}

		Shape.CreateLines(color, ShapeFlags.ONCE | ShapeFlags.NOZBUFFER, points, OUTLINE_CIRCLE_POINT_COUNT);
	}

	//------------------------------------------------------------------------------------------------
	protected void DrawBoxOutline(BaseWorld world, vector centerPos, float width, float length, float angleRAD, int color)
	{
		float halfW = width * 0.5;
		float halfL = length * 0.5;

		float sinA = Math.Sin(angleRAD);
		float cosA = Math.Cos(angleRAD);

		// Enfusion yaw rotates clockwise around +Y: +Z forward -> (sin, 0, cos), +X right -> (cos, 0, -sin).
		float rightX = cosA;
		float rightZ = -sinA;
		float fwdX = sinA;
		float fwdZ = cosA;

		float cornersLX[5] = { -halfW,  halfW,  halfW, -halfW, -halfW };
		float cornersLZ[5] = {  halfL,  halfL, -halfL, -halfL,  halfL };

		vector points[OUTLINE_BOX_POINT_COUNT];
		float subdivStep = 1.0 / OUTLINE_BOX_EDGE_SUBDIVS;
		int idx = 0;

		for (int edge = 0; edge < 4; edge++)
		{
			float startLX = cornersLX[edge];
			float startLZ = cornersLZ[edge];
			float endLX = cornersLX[edge + 1];
			float endLZ = cornersLZ[edge + 1];

			for (int s = 0; s < OUTLINE_BOX_EDGE_SUBDIVS; s++)
			{
				float t = s * subdivStep;
				float lx = Math.Lerp(startLX, endLX, t);
				float lz = Math.Lerp(startLZ, endLZ, t);

				float wx = centerPos[0] + rightX * lx + fwdX * lz;
				float wz = centerPos[2] + rightZ * lx + fwdZ * lz;
				float wy = world.GetSurfaceY(wx, wz) + OUTLINE_HEIGHT_OFFSET;
				points[idx] = Vector(wx, wy, wz);
				idx++;
			}
		}

		points[OUTLINE_BOX_POINT_COUNT - 1] = points[0];
		Shape.CreateLines(color, ShapeFlags.ONCE | ShapeFlags.NOZBUFFER, points, OUTLINE_BOX_POINT_COUNT);
	}
}
