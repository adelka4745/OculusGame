using System.Collections;
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.XR;

namespace GorillaTagVR
{
    /// <summary>
    /// C# Скрипт перемещения руками в стиле Gorilla Tag (GTag Locomotion) для Unity & Meta Quest.
    /// </summary>
    public class GorillaTagLocomotion : MonoBehaviour
    {
        [Header("Настройки физики Gorilla Tag")]
        public Transform headTransform;          // HMD Гарнитура Meta Quest
        public Transform leftHandTransform;      // Левый контроллер/рука
        public Transform rightHandTransform;     // Правый контроллер/рука

        public float handRadius = 0.11f;          // Радиус сферы руки (11 см)
        public float bodyRadius = 0.35f;          // Радиус туловища
        public float bounceMultiplier = 1.15f;    // Сила отталкивания
        public float maxJumpSpeed = 14f;          // Максимальная скорость прыжка
        public float gravity = -9.81f;            // Гравитация

        [Header("Слои коллизий")]
        public LayerMask groundLayers;            // Слои деревьев, пола и лабиринта

        private Vector3 playerVelocity;
        private Vector3 lastLeftHandPos;
        private Vector3 lastRightHandPos;
        private bool isGrounded;

        void Start()
        {
            if (headTransform == null) headTransform = Camera.main.transform;
            lastLeftHandPos = leftHandTransform.position;
            lastRightHandPos = rightHandTransform.position;
        }

        void Update()
        {
            float deltaTime = Time.deltaTime;
            if (deltaTime <= 0.0001f) return;

            // 1. Вычисляем физическую скорость рук
            Vector3 leftHandVel = (leftHandTransform.position - lastLeftHandPos) / deltaTime;
            Vector3 rightHandVel = (rightHandTransform.position - lastRightHandPos) / deltaTime;

            lastLeftHandPos = leftHandTransform.position;
            lastRightHandPos = rightHandTransform.position;

            // 2. Проверка соприкосновения рук с объектами
            bool leftHit = ProcessHandTouch(leftHandTransform.position, leftHandVel);
            bool rightHit = ProcessHandTouch(rightHandTransform.position, rightHandVel);

            isGrounded = leftHit || rightHit;

            // 3. Гравитация
            if (!isGrounded)
            {
                playerVelocity.y += gravity * deltaTime;
            }

            // 4. Движение тела игрока
            transform.position += playerVelocity * deltaTime;
        }

        private bool ProcessHandTouch(Vector3 handPos, Vector3 handVel)
        {
            Collider[] colliders = Physics.OverlapSphere(handPos, handRadius, groundLayers);
            if (colliders.Length > 0)
            {
                // Если сфера руки касается поверхности
                Vector3 closestPoint = colliders[0].ClosestPoint(handPos);
                Vector3 normal = (handPos - closestPoint).normalized;

                // Если рука двигалась по направлению к поверхности (скалярное < 0)
                if (Vector3.Dot(handVel, normal) < 0f)
                {
                    Vector3 pushImpulse = -handVel * bounceMultiplier;
                    if (pushImpulse.magnitude > maxJumpSpeed)
                    {
                        pushImpulse = pushImpulse.normalized * maxJumpSpeed;
                    }

                    playerVelocity = pushImpulse;

                    // Вибрация контроллеров Meta Quest (OVRInput Haptics)
                    TriggerHapticFeedback(handVel.magnitude);
                }
                return true;
            }
            return false;
        }

        private void TriggerHapticFeedback(float speed)
        {
            float amplitude = Mathf.Clamp01(speed / 10f);
            // OVRInput.SetControllerVibration(amplitude, amplitude, OVRInput.Controller.RTouch);
        }
    }
}
