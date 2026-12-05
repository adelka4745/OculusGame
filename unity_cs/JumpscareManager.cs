using System.Collections;
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.UI;

namespace ScaryBaboonHorror
{
    /// <summary>
    /// C# Скрипт джампскейра, крика и превращения в Лавовую Обезьяну для Unity & Meta Quest VR.
    /// </summary>
    public class JumpscareManager : MonoBehaviour
    {
        public static JumpscareManager Instance;

        [Header("3D Джампскейр Эффекты")]
        public CanvasGroup jumpscareCanvasGroup;
        public Image jumpscareImage;
        public AudioSource audioSource;
        public AudioClip screamSound;

        [Header("Спавн и Превращение")]
        public Transform playerTransform;
        public Transform spawnPoint;
        public Material lavaMonkeyMaterial;
        public Renderer playerBodyRenderer;

        private void Awake()
        {
            Instance = this;
            if (jumpscareCanvasGroup != null) jumpscareCanvasGroup.alpha = 0f;
        }

        public void TriggerJumpscare(string monsterName)
        {
            StartCoroutine(JumpscareRoutine(monsterName));
        }

        private IEnumerator JumpscareRoutine(string monsterName)
        {
            Debug.Log($"😱 JUMPSCARE! Игрока поймал монстр: {monsterName}");

            // 1. Воспроизведение звука крика в VR гарнитуре
            if (audioSource != null && screamSound != null)
            {
                audioSource.PlayOneShot(screamSound);
            }

            // 2. Вспышка красного экрана в VR глазах
            if (jumpscareCanvasGroup != null)
            {
                jumpscareCanvasGroup.alpha = 1f;
            }

            // Вибрация обоих контроллеров Quest
            // OVRInput.SetControllerVibration(1f, 1f, OVRInput.Controller.All);

            yield return new WaitForSeconds(1.5f);

            // 3. Превращение в Лавовую Обезьяну (Lava Monkey Material)
            if (playerBodyRenderer != null && lavaMonkeyMaterial != null)
            {
                playerBodyRenderer.material = lavaMonkeyMaterial;
            }

            // 4. Перемещение игрока в спавн
            if (playerTransform != null && spawnPoint != null)
            {
                playerTransform.position = spawnPoint.position;
            }

            // Погашение вспышки
            if (jumpscareCanvasGroup != null)
            {
                jumpscareCanvasGroup.alpha = 0f;
            }
        }
    }
}
