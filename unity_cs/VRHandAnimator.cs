using System.Collections;
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.XR;

namespace GorillaTagVR
{
    /// <summary>
    /// C# Скрипт анимации 3D кистей рук обезьянки Gorilla Tag для Unity & Meta Quest.
    /// </summary>
    public class VRHandAnimator : MonoBehaviour
    {
        public Animator leftHandAnimator;
        public Animator rightHandAnimator;

        [Header("Параметры анимации")]
        public string flexParam = "Flex";
        public string pointParam = "Point";

        void Update()
        {
            // Считывание значений курков и захвата (Trigger / Grip) с контроллеров Meta Quest
            float leftGrip = InputBridge.GetGripValue(XRNode.LeftHand);
            float rightGrip = InputBridge.GetGripValue(XRNode.RightHand);

            float leftTrigger = InputBridge.GetTriggerValue(XRNode.LeftHand);
            float rightTrigger = InputBridge.GetTriggerValue(XRNode.RightHand);

            if (leftHandAnimator != null)
            {
                leftHandAnimator.SetFloat(flexParam, leftGrip);
                leftHandAnimator.SetFloat(pointParam, leftTrigger);
            }

            if (rightHandAnimator != null)
            {
                rightHandAnimator.SetFloat(flexParam, rightGrip);
                rightHandAnimator.SetFloat(pointParam, rightTrigger);
            }
        }
    }

    public static class InputBridge
    {
        public static float GetGripValue(XRNode node)
        {
            InputDevice device = InputDevices.GetDeviceAtXRNode(node);
            if (device.TryGetFeatureValue(CommonUsages.grip, out float value))
            {
                return value;
            }
            return 0f;
        }

        public static float GetTriggerValue(XRNode node)
        {
            InputDevice device = InputDevices.GetDeviceAtXRNode(node);
            if (device.TryGetFeatureValue(CommonUsages.trigger, out float value))
            {
                return value;
            }
            return 0f;
        }
    }
}
