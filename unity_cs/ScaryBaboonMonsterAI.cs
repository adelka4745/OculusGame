using System.Collections;
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.AI;

namespace ScaryBaboonHorror
{
    public enum MonsterType
    {
        Daisy,   // 🔴 Красный бабуин Дейзи
        Kikker,  // 🟢 Зеленая лягушка-бабуин
        Pico,    // 🖤 Теневой Сталкер
        Bob      // 🔥 Огненный Лавовый Кинг
    }

    public enum AIState
    {
        Patrol,
        Chase,
        Jumpscare
    }

    /// <summary>
    /// C# ИИ Монстра Scary Baboon для Unity & Meta Quest VR.
    /// </summary>
    public class ScaryBaboonMonsterAI : MonoBehaviour
    {
        [Header("Настройки Монстра")]
        public MonsterType monsterType = MonsterType.Daisy;
        public Transform playerTransform;
        public Transform[] waypoints;

        public float patrolSpeed = 3.5f;
        public float chaseSpeed = 8.0f;
        public float detectionRadius = 12.0f;
        public float attackRadius = 1.6f;

        private NavMeshAgent navAgent;
        private AIState currentState = AIState.Patrol;
        private int currentWaypointIndex = 0;

        void Start()
        {
            navAgent = GetComponent<NavMeshAgent>();
            if (playerTransform == null && Camera.main != null)
            {
                playerTransform = Camera.main.transform;
            }

            if (navAgent != null)
            {
                navAgent.speed = patrolSpeed;
            }
        }

        void Update()
        {
            if (playerTransform == null) return;

            float distToPlayer = Vector3.Distance(transform.position, playerTransform.position);

            // Особенность Pico (Теневой Сталкер): замирает, если игрок смотрит прямо на него
            if (monsterType == MonsterType.Pico)
            {
                Vector3 dirToMonster = (transform.position - playerTransform.position).normalized;
                if (Vector3.Dot(dirToMonster, playerTransform.forward) > 0.6f)
                {
                    if (navAgent != null) navAgent.isStopped = true;
                    return;
                }
            }

            if (navAgent != null) navAgent.isStopped = false;

            switch (currentState)
            {
                case AIState.Patrol:
                    if (distToPlayer <= detectionRadius)
                    {
                        currentState = AIState.Chase;
                        if (navAgent != null) navAgent.speed = chaseSpeed;
                    }
                    else
                    {
                        PatrolBehavior();
                    }
                    break;

                case AIState.Chase:
                    if (distToPlayer > detectionRadius * 1.5f)
                    {
                        currentState = AIState.Patrol;
                        if (navAgent != null) navAgent.speed = patrolSpeed;
                    }
                    else if (distToPlayer <= attackRadius)
                    {
                        currentState = AIState.Jumpscare;
                        TriggerJumpscare();
                    }
                    else
                    {
                        if (navAgent != null) navAgent.SetDestination(playerTransform.position);
                    }
                    break;

                case AIState.Jumpscare:
                    if (navAgent != null) navAgent.isStopped = true;
                    break;
            }
        }

        private void PatrolBehavior()
        {
            if (waypoints == null || waypoints.Length == 0 || navAgent == null) return;

            if (!navAgent.hasPath || navAgent.remainingDistance < 1.0f)
            {
                currentWaypointIndex = (currentWaypointIndex + 1) % waypoints.Length;
                navAgent.SetDestination(waypoints[currentWaypointIndex].position);
            }
        }

        private void TriggerJumpscare()
        {
            Debug.Log($"👹 JUMPSCARE! Вас поймал монстр: {monsterType}");
            // Вызов джампскейр оверлея, звука и эффекта
        }
    }
}
