using System.Collections;
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.UI;

namespace GorillaTagVR
{
    /// <summary>
    /// C# Скрипт 3D Наручного HUD (3D Wrist Canvas) на запястье обезьяны в VR.
    /// </summary>
    public class WorldHUD3D : MonoBehaviour
    {
        [Header("3D UI Компоненты")]
        public Text rublesText;
        public Text speedText;
        public Text monsterAlertText;

        public ScaryBaboonHorror.HorrorRublesShop shopManager;
        public Transform playerTransform;

        private Vector3 lastPos;

        void Start()
        {
            if (playerTransform != null) lastPos = playerTransform.position;
        }

        void Update()
        {
            float deltaTime = Time.deltaTime;
            if (deltaTime <= 0.0001f) return;

            // 1. Расчет скорости в м/с
            if (playerTransform != null)
            {
                float speed = (playerTransform.position - lastPos).magnitude / deltaTime;
                lastPos = playerTransform.position;

                if (speedText != null)
                {
                    speedText.text = $"Скорость: {speed:F1} m/s";
                }
            }

            // 2. Отображение баланса Horror Rubles
            if (shopManager != null && rublesText != null)
            {
                rublesText.text = $"💎 {shopManager.horrorRubles} HR";
            }
        }

        public void SetMonsterAlert(string monsterName, float distance)
        {
            if (monsterAlertText != null)
            {
                monsterAlertText.text = $"⚠️ {monsterName}: {distance:F1}m";
            }
        }
    }
}
